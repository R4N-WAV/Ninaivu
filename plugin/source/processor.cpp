#include "processor.h"
#include "ids.h"
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"
#include <algorithm>
#include <cstring>
#include <thread>

using namespace Steinberg;
using namespace Steinberg::Vst;

namespace nnv::vst {

Processor::Processor() {
    setControllerClass(kControllerUID);
    for (int i = 0; i < kNumParams; ++i) mirror_[static_cast<size_t>(i)].store(defaultNormalized(desc(i)));
}

tresult PLUGIN_API Processor::initialize(FUnknown* context) {
    const tresult r = AudioEffect::initialize(context);
    if (r != kResultOk) return r;
    addAudioInput(STR16("Input"), SpeakerArr::kStereo);
    addAudioOutput(STR16("Output"), SpeakerArr::kStereo);
    dx_ = std::make_unique<DataExchangeHandler>(this, [](DataExchangeHandler::Config& c, const ProcessSetup&) {
        c.blockSize = sizeof(nnv::Telemetry);
        c.numBlocks = 8;
        c.userContextID = 1;
        return true;
    });
    return kResultOk;
}

tresult PLUGIN_API Processor::setBusArrangements(SpeakerArrangement* inputs, int32 numIns, SpeakerArrangement* outputs, int32 numOuts) {
    if (numIns != 1 || numOuts != 1) return kResultFalse;
    const auto in = inputs[0], out = outputs[0];
    const bool ok = (in == SpeakerArr::kStereo && out == SpeakerArr::kStereo) || (in == SpeakerArr::kMono && out == SpeakerArr::kStereo) ||
                    (in == SpeakerArr::kMono && out == SpeakerArr::kMono);
    if (!ok) return kResultFalse; // unsupported layouts rejected before playback
    inChannels_ = SpeakerArr::getChannelCount(in);
    outChannels_ = SpeakerArr::getChannelCount(out);
    return AudioEffect::setBusArrangements(inputs, numIns, outputs, numOuts);
}

tresult PLUGIN_API Processor::connect(IConnectionPoint* other) {
    const tresult r = AudioEffect::connect(other);
    if (dx_) dx_->onConnect(other, getHostContext());
    return r;
}

tresult PLUGIN_API Processor::disconnect(IConnectionPoint* other) {
    if (dx_) dx_->onDisconnect(other);
    return AudioEffect::disconnect(other);
}

tresult PLUGIN_API Processor::canProcessSampleSize(int32 s) { return s == kSample32 ? kResultTrue : kResultFalse; }

tresult PLUGIN_API Processor::setupProcessing(ProcessSetup& setup) {
    rate_ = setup.sampleRate;
    setup_ = setup;
    if (!engine_.prepare({rate_, setup.maxSamplesPerBlock})) return kResultFalse;
    const size_t cap = static_cast<size_t>(std::max<int32>(setup.maxSamplesPerBlock, 1024));
    scratchL_.assign(cap, 0.f);
    scratchR_.assign(cap, 0.f);
    monoIn_.assign(cap, 0.f);
    prepared_ = true;
    return AudioEffect::setupProcessing(setup);
}

tresult PLUGIN_API Processor::setActive(TBool state) {
    active_ = state;
    if (state && prepared_) {
        engine_.reset(ResetReason::HostReset);
        wasPlaying_ = false;
        if (dx_) dx_->onActivate(setup_);
    } else if (!state && dx_) {
        dx_->onDeactivate();
    }
    return AudioEffect::setActive(state);
}

uint32 PLUGIN_API Processor::getTailSamples() {
    const double t = std::ceil(921.0 * rate_);
    return t > 4294967294.0 ? kInfiniteTail - 1 : static_cast<uint32>(t);
}

void Processor::runEngine(const float* iL, const float* iR, float* oL, float* oR, int n, const nnv::Clock& clk) {
    // Split into chunks no larger than the scratch capacity; ramps keep the host timeline by inserting the
    // interpolated value at each internal chunk end (§12.2 "retain original offset coordinates").
    const int cap = static_cast<int>(scratchL_.size());
    std::array<double, kNumParams> prevVal{};
    std::array<int, kNumParams> prevOff{};
    for (int i = 0; i < kNumParams; ++i) { prevVal[static_cast<size_t>(i)] = engine_.paramNormalized(desc(i).id); prevOff[static_cast<size_t>(i)] = -1; }
    int start = 0, pi = 0;
    nnv::Clock c = clk;
    do {
        const int len = std::min(cap, n - start);
        int m = 0;
        while (pi < npts_ && pts_[static_cast<size_t>(pi)].p.offset < start + len) {
            ParamPoint p = pts_[static_cast<size_t>(pi)].p;
            const int idx = paramIndex(p.id);
            if (idx >= 0) { prevVal[static_cast<size_t>(idx)] = p.value; prevOff[static_cast<size_t>(idx)] = p.offset; }
            p.offset -= start;
            chunkPts_[static_cast<size_t>(m++)] = p;
            ++pi;
        }
        if (start + len < n) {
            // boundary values for continuous parameters whose next point lies beyond this chunk
            std::array<bool, kNumParams> done{};
            for (int q = pi; q < npts_; ++q) {
                const ParamPoint& p = pts_[static_cast<size_t>(q)].p;
                const int idx = paramIndex(p.id);
                if (idx < 0 || done[static_cast<size_t>(idx)] || isDiscrete(desc(idx))) continue;
                done[static_cast<size_t>(idx)] = true;
                const int b = start + len - 1;
                const double v0 = prevVal[static_cast<size_t>(idx)];
                const int o0 = prevOff[static_cast<size_t>(idx)];
                const double vb = v0 + (p.value - v0) * static_cast<double>(b - o0) / static_cast<double>(p.offset - o0);
                chunkPts_[static_cast<size_t>(m++)] = {len - 1, p.id, vb};
                prevVal[static_cast<size_t>(idx)] = vb;
                prevOff[static_cast<size_t>(idx)] = b;
            }
            std::stable_sort(chunkPts_.begin(), chunkPts_.begin() + m, [](const ParamPoint& a, const ParamPoint& b) { return a.offset < b.offset; });
        }
        float* l = (outChannels_ == 1 || !oR) ? scratchL_.data() : oL + start;
        float* r = (outChannels_ == 1 || !oR) ? scratchR_.data() : oR + start;
        engine_.process(iL ? iL + start : nullptr, iR ? iR + start : nullptr, oL ? l : nullptr, oL ? r : nullptr, len,
                        chunkPts_.data(), m, c);
        if (oL && (outChannels_ == 1 || !oR))
            for (int i = 0; i < len; ++i) oL[start + i] = 0.5f * (scratchL_[static_cast<size_t>(i)] + scratchR_[static_cast<size_t>(i)]);
        c.discontinuity = false;
        start += len;
    } while (start < n);
}

tresult PLUGIN_API Processor::process(ProcessData& data) {
    if (!prepared_) return kResultOk;
    // 1. validated snapshot from setState (preset during playback: engine fades, applies, invalidates)
    int expect = 2;
    if (mailbox_.compare_exchange_strong(expect, 3, std::memory_order_acquire)) {
        engine_.requestSnapshot(pendingNorm_, pendingSound_, pendingSpace_);
        mailbox_.store(0, std::memory_order_release);
    }
    expect = 2;
    if (spaceBox_.compare_exchange_strong(expect, 3, std::memory_order_acquire)) {
        engine_.setSpace(liveSpace_);
        spaceBox_.store(0, std::memory_order_release);
    }
    // 2. normalized queue points, all of them, in time order (stable by queue then point index)
    npts_ = 0;
    if (auto* changes = data.inputParameterChanges) {
        const int32 nq = changes->getParameterCount();
        for (int32 q = 0; q < nq; ++q) {
            IParamValueQueue* queue = changes->getParameterData(q);
            if (!queue) continue;
            const ParamID id = queue->getParameterId();
            const int32 np = queue->getPointCount();
            for (int32 k = 0; k < np && npts_ < kMaxPts; ++k) {
                int32 off;
                ParamValue v;
                if (queue->getPoint(k, off, v) != kResultOk) continue;
                pts_[static_cast<size_t>(npts_)] = {{std::max<int32>(0, off), static_cast<uint32_t>(id), v}, npts_};
                ++npts_;
            }
        }
        std::sort(pts_.begin(), pts_.begin() + npts_, [](const Pt& a, const Pt& b) {
            return a.p.offset < b.p.offset || (a.p.offset == b.p.offset && a.seq < b.seq);
        });
    }
    // 3. host context (read only if present)
    nnv::Clock clk;
    if (const ProcessContext* ctx = data.processContext) {
        if ((ctx->state & ProcessContext::kTempoValid) != 0) { clk.bpm = ctx->tempo; clk.tempoValid = true; }
        clk.playing = (ctx->state & ProcessContext::kPlaying) != 0;
        clk.projectSample = ctx->projectTimeSamples;
        if (clk.playing && wasPlaying_ && ctx->projectTimeSamples != expectedPos_) {
            const bool loopJump = (ctx->state & ProcessContext::kCycleActive) != 0 && ctx->projectTimeSamples < expectedPos_;
            clk.discontinuity = !loopJump; // a recognised cycle boundary keeps the tape so phrases spill over
        }
        wasPlaying_ = clk.playing;
        expectedPos_ = ctx->projectTimeSamples + data.numSamples;
    }
    // 4. audio (zero buses / zero samples are parameter-only calls)
    const int n = data.numSamples;
    const float* iL = nullptr;
    const float* iR = nullptr;
    float* oL = nullptr;
    float* oR = nullptr;
    if (data.numInputs > 0 && data.inputs && data.inputs[0].channelBuffers32) {
        iL = data.inputs[0].channelBuffers32[0];
        iR = data.inputs[0].numChannels > 1 ? data.inputs[0].channelBuffers32[1] : iL; // mono input duplicated
    }
    if (data.numOutputs > 0 && data.outputs && data.outputs[0].channelBuffers32) {
        oL = data.outputs[0].channelBuffers32[0];
        oR = data.outputs[0].numChannels > 1 ? data.outputs[0].channelBuffers32[1] : nullptr;
    }
    if (n <= 0) {
        // parameter-only call: apply final values of every queue (flush)
        for (int i = 0; i < npts_; ++i) chunkPts_[static_cast<size_t>(i)] = pts_[static_cast<size_t>(i)].p;
        engine_.process(nullptr, nullptr, nullptr, nullptr, 0, chunkPts_.data(), npts_, clk);
    } else {
        runEngine(iL, iR, oL, oR, n, clk);
        if (data.numOutputs > 0) data.outputs[0].silenceFlags = engine_.outputWasSilent() ? ((uint64(1) << data.outputs[0].numChannels) - 1) : 0;
    }
    for (int i = 0; i < kNumParams; ++i) mirror_[static_cast<size_t>(i)].store(engine_.paramNormalized(desc(i).id), std::memory_order_relaxed);
    // ~30 Hz display telemetry; drops silently when the queue is full
    teleCountdown_ -= n;
    if (dx_ && teleCountdown_ <= 0) {
        teleCountdown_ = static_cast<int64_t>(rate_ / 30.0);
        auto block = dx_->getCurrentOrNewBlock();
        if (block.blockID != InvalidDataExchangeBlockID && block.size >= sizeof(nnv::Telemetry)) {
            const nnv::Telemetry t = engine_.telemetry();
            std::memcpy(block.data, &t, sizeof t);
            dx_->sendCurrentBlock();
        }
    }
    return kResultOk;
}

tresult PLUGIN_API Processor::setState(IBStream* state) {
    if (!state) return kResultFalse;
    std::array<uint8_t, kStateMaxBytes + 1> buf{};
    int32 got = 0;
    size_t total = 0;
    while (total < buf.size()) {
        if (state->read(buf.data() + total, static_cast<int32>(buf.size() - total), &got) != kResultOk || got <= 0) break;
        total += static_cast<size_t>(got);
    }
    Snapshot s;
    if (total > kStateMaxBytes || !decodeState(buf.data(), total, s)) return kResultFalse; // transactional
    return postSnapshot(s) ? kResultOk : kResultFalse;
}

bool Processor::postSnapshot(const Snapshot& s) {
    for (int i = 0; i < kNumParams; ++i) mirror_[static_cast<size_t>(i)].store(s.norm[static_cast<size_t>(i)]);
    soundMirror_.store(static_cast<int>(s.sound));
    { std::lock_guard<std::mutex> g(spaceMirrorMx_); spaceMirror_ = s.space; }
    int stale = 2;
    spaceBox_.compare_exchange_strong(stale, 0);   // older than this snapshot
    if (!active_) {
        // project open: initialise immediately at restored values (no glide from defaults)
        for (int i = 0; i < kNumParams; ++i) engine_.setParamNormalized(desc(i).id, s.norm[static_cast<size_t>(i)]);
        engine_.setSoundMode(s.sound);
        engine_.setSpace(s.space);
        if (prepared_) engine_.reset(ResetReason::Preset);
        return true;
    }
    // during playback: hand a validated snapshot to the audio thread (single-slot, latest wins)
    claim(mailbox_);
    pendingNorm_ = s.norm;
    pendingSound_ = s.sound;
    pendingSpace_ = s.space;
    mailbox_.store(2, std::memory_order_release);
    return true;
}

void Processor::claim(std::atomic<int>& box) {
    for (;;) {
        int cur = box.load(std::memory_order_acquire);
        if (cur == 3 || cur == 1) { std::this_thread::yield(); continue; } // non-audio thread may wait briefly
        if (box.compare_exchange_weak(cur, 1, std::memory_order_acq_rel)) break;
    }
}

bool Processor::postSpace(const SpaceSettings& s) {
    if (!s.valid() || soundMirror_.load() != static_cast<int>(SoundMode::Space)) return false;
    { std::lock_guard<std::mutex> g(spaceMirrorMx_); spaceMirror_ = s; }
    if (!active_) {
        engine_.setSpace(s);
        if (prepared_) engine_.reset(ResetReason::Preset);
        return true;
    }
    claim(spaceBox_);
    liveSpace_ = s;
    spaceBox_.store(2, std::memory_order_release);
    return true;
}

tresult PLUGIN_API Processor::notify(IMessage* message) {
    const bool space = message && FIDStringsEqual(message->getMessageID(), kMsgSpace);
    if (space || (message && FIDStringsEqual(message->getMessageID(), kMsgSnapshot))) {
        const void* data = nullptr;
        uint32 size = 0;
        Snapshot s;
        if (message->getAttributes()->getBinary("nnv1", data, size) != kResultOk ||
            !decodeState(static_cast<const uint8_t*>(data), size, s)) return kResultFalse;
        if (space) return s.sound == SoundMode::Space && postSpace(s.space) ? kResultOk : kResultFalse;
        return postSnapshot(s) ? kResultOk : kResultFalse;
    }
    return AudioEffect::notify(message);
}

tresult PLUGIN_API Processor::getState(IBStream* state) {
    if (!state) return kResultFalse;
    Snapshot s = Snapshot::defaults();
    for (int i = 0; i < kNumParams; ++i) s.norm[static_cast<size_t>(i)] = mirror_[static_cast<size_t>(i)].load(std::memory_order_relaxed);
    s.sound = static_cast<SoundMode>(soundMirror_.load());
    { std::lock_guard<std::mutex> g(spaceMirrorMx_); s.space = spaceMirror_; }
    const auto bytes = encodeState(s);
    int32 written = 0;
    return state->write(const_cast<uint8_t*>(bytes.data()), static_cast<int32>(bytes.size()), &written) == kResultOk &&
                   written == static_cast<int32>(bytes.size()) ? kResultOk : kResultFalse;
}

} // namespace nnv::vst
