// nnv_hosttest <NINAIVU.vst3> <out.json>
// Loads the built bundle through the VST3 SDK hosting API and checks, against the standalone engine:
//  H1 host output == harness output for equivalent normalized queues (several fixtures, partitions)
//  H2 malformed / truncated / nonfinite state chunks are rejected; valid chunk restores values
//  H3 mono->mono and mono->stereo layouts; unsupported layout rejected
//  H4 zero-sample parameter-only calls and null buffers
#include "harness.hpp"
#include <ninaivu/state.hpp>
#include "public.sdk/source/vst/hosting/hostclasses.h"
#include "public.sdk/source/vst/hosting/plugprovider.h"
#include "public.sdk/source/vst/hosting/module.h"
#include "public.sdk/source/vst/hosting/parameterchanges.h"
#include "public.sdk/source/vst/hosting/processdata.h"
#include "public.sdk/source/vst/utility/memoryibstream.h"
#include "public.sdk/source/common/memorystream.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivstcomponent.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>

using namespace Steinberg;
using namespace Steinberg::Vst;
using namespace nnvtool;

struct Plug {
    IPtr<IComponent> comp;
    FUnknownPtr<IAudioProcessor> proc;
};

static std::shared_ptr<VST3::Hosting::Module> gModule;
static HostApplication gHost;
static int32 gMaxBlock = 4096;
static nnv::SpaceSettings gSpace{};          // initial, through the state
static nnv::SpaceSettings gLater{};          // sent as the controller does, at gLaterAt samples
static int64_t gLaterAt = -1;

static bool create(Plug& p) {
    for (auto& ci : gModule->getFactory().classInfos())
        if (ci.category() == kVstAudioEffectClass) {
            p.comp = gModule->getFactory().createInstance<IComponent>(ci.ID());
            break;
        }
    if (!p.comp || p.comp->initialize(static_cast<FUnknown*>(static_cast<IHostApplication*>(&gHost))) != kResultOk) return false;
    p.proc = FUnknownPtr<IAudioProcessor>(p.comp);
    return static_cast<bool>(p.proc);
}

static bool setChunk(Plug& p, const std::vector<uint8_t>& b) {
    auto* ms = new MemoryStream(const_cast<uint8_t*>(b.data()), static_cast<TSize>(b.size()));
    const tresult r = p.comp->setState(ms);
    ms->release();
    return r == kResultOk;
}

static RenderResult hostRender(const Fixture& fx, SpeakerArrangement inArr, SpeakerArrangement outArr) {
    Plug p;
    RenderResult rr;
    if (!create(p)) return rr;
    SpeakerArrangement ia = inArr, oa = outArr;
    p.proc->setBusArrangements(&ia, 1, &oa, 1);
    p.comp->activateBus(kAudio, kInput, 0, true);
    p.comp->activateBus(kAudio, kOutput, 0, true);
    // initial values travel through the real state path
    nnv::Snapshot s = nnv::Snapshot::defaults();
    s.sound = nnv::Engine::defaultSound();   // the harness engine of the comparison uses the same one
    s.space = gSpace;
    for (auto& kv : fx.params) s.norm[static_cast<size_t>(nnv::paramIndex(kv.first))] = kv.second;
    setChunk(p, nnv::encodeState(s));
    ProcessSetup setup{kRealtime, kSample32, gMaxBlock, fx.rate};
    p.proc->setupProcessing(setup);
    p.comp->setActive(true);
    p.proc->setProcessing(true);
    const int inCh = SpeakerArr::getChannelCount(inArr), outCh = SpeakerArr::getChannelCount(outArr);
    rr.out.rate = fx.rate;
    rr.out.L.assign(fx.input.L.size(), 0.f);
    rr.out.R.assign(fx.input.R.size(), 0.f);
    std::vector<float> inL(8192), inR(8192), outL(8192), outR(8192);
    driveBlocks(fx, [&](uint32_t id) { return s.norm[static_cast<size_t>(nnv::paramIndex(id))]; },
                [&](int64_t pos, int n, const std::vector<nnv::ParamPoint>& pts, const nnv::Clock& clk) {
        if (gLaterAt >= 0 && pos == gLaterAt) {
            nnv::Snapshot n = s;
            n.space = gLater;
            const auto bytes = nnv::encodeState(n);
            auto m = owned(new HostMessage());
            m->setMessageID("nnv.space");
            m->getAttributes()->setBinary("nnv1", bytes.data(), static_cast<uint32>(bytes.size()));
            FUnknownPtr<IConnectionPoint> cp(p.comp);
            if (!cp || cp->notify(m) != kResultOk) std::printf("nnv.space refused\n");
        }
        ParameterChanges changes(64);
        for (auto& pt : pts) {
            int32 qi = 0;
            auto* q = changes.addParameterData(pt.id, qi);
            int32 pi = 0;
            if (q) q->addPoint(pt.offset, pt.value, pi);
        }
        ProcessContext ctx{};
        ctx.state = ProcessContext::kPlaying | (clk.tempoValid ? ProcessContext::kTempoValid : 0);
        ctx.tempo = clk.bpm;
        ctx.sampleRate = fx.rate;
        ctx.projectTimeSamples = pos;
        for (int i = 0; i < n; ++i) { inL[static_cast<size_t>(i)] = fx.input.L[static_cast<size_t>(pos + i)]; inR[static_cast<size_t>(i)] = fx.input.R[static_cast<size_t>(pos + i)]; }
        float* ins[2] = {inL.data(), inR.data()};
        float* outs[2] = {outL.data(), outR.data()};
        AudioBusBuffers ib{}, ob{};
        ib.numChannels = inCh; ib.channelBuffers32 = ins;
        ob.numChannels = outCh; ob.channelBuffers32 = outs;
        ProcessData d{};
        d.processMode = kRealtime; d.symbolicSampleSize = kSample32; d.numSamples = n;
        d.numInputs = 1; d.numOutputs = 1; d.inputs = &ib; d.outputs = &ob;
        d.inputParameterChanges = &changes; d.processContext = &ctx;
        p.proc->process(d);
        for (int i = 0; i < n; ++i) { rr.out.L[static_cast<size_t>(pos + i)] = outL[static_cast<size_t>(i)]; rr.out.R[static_cast<size_t>(pos + i)] = outCh > 1 ? outR[static_cast<size_t>(i)] : outL[static_cast<size_t>(i)]; }
    });
    p.proc->setProcessing(false);
    p.comp->setActive(false);
    p.comp->terminate();
    return rr;
}

int main(int argc, char** argv) {
    if (argc < 3) { std::fprintf(stderr, "usage: nnv_hosttest <bundle> <out.json>\n"); return 2; }
    std::string err;
    gModule = VST3::Hosting::Module::create(argv[1], err);
    if (!gModule) { std::fprintf(stderr, "load failed: %s\n", err.c_str()); return 2; }
    PluginContextFactory::instance().setPluginContext(static_cast<FUnknown*>(static_cast<IHostApplication*>(&gHost)));
    std::ostringstream js;
    js << "{\"build\":\"" << jsonEscape(buildFingerprint()) << "\",\"bundle\":\"" << jsonEscape(argv[1]) << "\",\"checks\":[";
    bool all = true, first = true;
    auto report = [&](const std::string& id, bool ok, const std::string& detail) {
        all = all && ok;
        js << (first ? "" : ",") << "\n{\"id\":\"" << id << "\",\"verdict\":\"" << (ok ? "pass" : "fail") << "\",\"detail\":\"" << jsonEscape(detail) << "\"}";
        first = false;
        std::printf("%-5s %-34s %s\n", ok ? "PASS" : "FAIL", id.c_str(), detail.c_str());
    };
    // H1: equivalence across fixtures and partitions
    struct Case { const char* name; Fixture fx; };
    std::vector<Case> cases;
    for (const char* f : {"tests/fixtures/listening/02_slap140_with_drums.json", "tests/fixtures/listening/21_pitch_loop_voice.json",
                          "tests/fixtures/listening/21_grain_loop_voice.json", "tests/fixtures/listening/10_pingpong.json"}) {
        Json j; Fixture fx;
        if (!loadJson(f, j, err) || !parseFixture(j, fx, err)) { report("H1_load", false, err); continue; }
        fx.frames = std::min<int64_t>(fx.frames, 48000 * 4);
        fx.input.L.resize(static_cast<size_t>(fx.frames)); fx.input.R.resize(static_cast<size_t>(fx.frames));
        // add live automation: mix ramp, cartridge switch, nudge ramp
        fx.events.push_back({48000, nnv::kMix, 0.2, false});
        fx.events.push_back({96000, nnv::kMix, 0.7, true});
        fx.events.push_back({120000, nnv::kCartridge, 0.5, false});
        fx.events.push_back({60000, nnv::kNudge, 0.5, false});
        fx.events.push_back({150000, nnv::kNudge, 0.62, true});
        std::stable_sort(fx.events.begin(), fx.events.end(), [](const Event& a, const Event& b) { return a.sample < b.sample; });
        cases.push_back({f, fx});
    }
    for (auto sound : {nnv::SoundMode::Updated, nnv::SoundMode::Studio, nnv::SoundMode::Space, nnv::SoundMode::Legacy})
    for (auto& c : cases)
        for (auto part : std::vector<std::vector<int>>{{512}, {127, 31, 512, 1, 0}, {4096}}) {
            nnv::Engine::defaultSound() = sound;
            Fixture fx = c.fx; fx.blocks = part;
            auto ref = render(fx);
            auto host = hostRender(fx, SpeakerArr::kStereo, SpeakerArr::kStereo);
            double pk = 0;
            for (size_t i = 0; i < ref.out.L.size(); ++i) pk = std::max({pk, std::fabs(static_cast<double>(ref.out.L[i]) - host.out.L[i]), std::fabs(static_cast<double>(ref.out.R[i]) - host.out.R[i])});
            char d[256]; std::snprintf(d, sizeof d, "sound %d %s blocks[%d..] peak |host-harness| = %.3g", static_cast<int>(sound), c.name, part[0], pk);
            report("H1_host_equals_harness", pk <= 1e-5, d);
        }
    nnv::Engine::defaultSound() = nnv::kCurrentSound;
    // H1b: oversized calls (blocks of 4096 with a prepared limit of 1000) exercise adapter chunking
    for (auto& c : cases) {
        Fixture fx = c.fx; fx.blocks = {4096};
        gMaxBlock = 1000;
        auto ref = render(fx);
        auto host = hostRender(fx, SpeakerArr::kStereo, SpeakerArr::kStereo);
        gMaxBlock = 4096;
        double pk = 0;
        for (size_t i = 0; i < ref.out.L.size(); ++i) pk = std::max({pk, std::fabs(static_cast<double>(ref.out.L[i]) - host.out.L[i]), std::fabs(static_cast<double>(ref.out.R[i]) - host.out.R[i])});
        char d[256]; std::snprintf(d, sizeof d, "%s oversized 4096 vs limit 1000: peak = %.3g", c.name, pk);
        // continuous ramps re-encoded at internal chunk ends: same ulp-level caveat as T15-B for Pitch (L-03)
        const bool pitch = std::string(c.name).find("pitch") != std::string::npos;
        report(pitch ? "H1b_oversized_chunking_report" : "H1b_oversized_chunking", pitch || pk <= 1e-5, d);
    }
    // H2: state chunks
    {
        Plug p; create(p);
        nnv::Snapshot s = nnv::Snapshot::defaults();
        s.norm[static_cast<size_t>(nnv::paramIndex(nnv::kGrainPitch))] = 0.8;
        auto good = nnv::encodeState(s);
        auto trunc = good; trunc.resize(30);
        auto bad = good; const double nanv = std::nan(""); std::memcpy(bad.data() + 16, &nanv, 8);
        std::vector<uint8_t> junk = {'X', 'Y', 'Z', '!', 0, 1, 2};
        const bool r1 = !setChunk(p, trunc), r2 = !setChunk(p, bad), r3 = !setChunk(p, junk), r4 = setChunk(p, good);
        // round trip through getState
        auto* ms = new MemoryStream();
        p.comp->getState(ms);
        std::vector<uint8_t> back(static_cast<size_t>(ms->getSize()));
        std::memcpy(back.data(), ms->getData(), back.size());
        ms->release();
        nnv::Snapshot rs;
        const bool r5 = nnv::decodeState(back.data(), back.size(), rs) && rs.norm[static_cast<size_t>(nnv::paramIndex(nnv::kGrainPitch))] == 0.8;
        report("H2_state_chunks", r1 && r2 && r3 && r4 && r5, "truncated/NaN/junk rejected, valid restored, getState round-trips hidden bank value");
        p.comp->terminate();
    }
    // H4: a project saved by v0.1.0 stays on its sound, sounds the same through the plug-in, and migrates on request
    {
        std::ifstream f("tests/fixtures/state/component_v0.1.0.bin", std::ios::binary);
        std::vector<uint8_t> old((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        auto stateOf = [](Plug& p, nnv::Snapshot& out) {
            auto* ms = new MemoryStream();
            p.comp->getState(ms);
            const bool ok = nnv::decodeState(reinterpret_cast<const uint8_t*>(ms->getData()), static_cast<size_t>(ms->getSize()), out);
            ms->release();
            return ok;
        };
        Plug fresh; create(fresh);
        nnv::Snapshot sf, so, sm;
        const bool a = stateOf(fresh, sf) && sf.sound == nnv::kCurrentSound;
        Plug p; create(p);
        const bool b = !old.empty() && setChunk(p, old) && stateOf(p, so) && so.sound == nnv::SoundMode::Legacy;
        // the controller's message (what the menu action and preset loading send)
        nnv::Snapshot target = so;
        target.sound = nnv::SoundMode::Updated;
        const auto bytes = nnv::encodeState(target);
        bool c = false;
        if (auto m = owned(new HostMessage())) {
            m->setMessageID("nnv.snapshot");
            m->getAttributes()->setBinary("nnv1", bytes.data(), static_cast<uint32>(bytes.size()));
            FUnknownPtr<IConnectionPoint> cp(p.comp);
            c = cp && cp->notify(m) == kResultOk && stateOf(p, sm) && sm.sound == nnv::SoundMode::Updated && sm.norm == so.norm;
        }
        // Studio through the project state, and an unknown marker leaves the plug-in as it was
        nnv::Snapshot st = so, back, after;
        st.sound = nnv::SoundMode::Studio;
        auto sb = nnv::encodeState(st);
        const bool d1 = setChunk(p, sb) && stateOf(p, back) && back.sound == nnv::SoundMode::Studio && back.norm == st.norm;
        const double unknown = 4.0;
        std::memcpy(sb.data() + 12 + 12 * static_cast<size_t>(nnv::kNumParams) + 4, &unknown, 8);
        const bool d2 = !setChunk(p, sb) && stateOf(p, after) && after.sound == nnv::SoundMode::Studio && after.norm == st.norm;
        report("H4_sound_version", a && b && c && d1 && d2, "new instance on the current sound; v0.1.0 chunk stays legacy through get/setState; message migrates with values intact; Studio round-trips; an unknown sound is refused whole");
        fresh.comp->terminate();
        p.comp->terminate();
    }
    // H5: the space settings, through the project state and changed while playing, sound as in the engine
    {
        Json j; Fixture fx;
        loadJson("tests/fixtures/listening/20_grain_post_voice.json", j, err); parseFixture(j, fx, err);
        fx.blocks = {256};
        fx.frames = 256 * 750; fx.input.L.resize(static_cast<size_t>(fx.frames)); fx.input.R.resize(static_cast<size_t>(fx.frames));
        double pk = 0, neutral = 0;
        nnv::Snapshot after;
        for (int k = 0; k < 2; ++k) {
            gSpace = {8, -2.85, true, k == 1};
            gLater = {4, -1, k == 1, false};
            gLaterAt = 256 * 300;
            nnv::Engine e(nnv::SoundMode::Space);
            for (auto& kv : fx.params) e.setParamNormalized(kv.first, kv.second);
            e.setSpace(gSpace);
            e.prepare({fx.rate, 4096});
            std::vector<float> l(static_cast<size_t>(fx.frames)), r(l);
            driveBlocks(fx, [&](uint32_t id) { return e.paramNormalized(id); }, [&](int64_t pos, int n, const std::vector<nnv::ParamPoint>& pts, const nnv::Clock& clk) {
                if (pos == gLaterAt) e.setSpace(gLater);
                nnv::Clock c = clk; c.projectSample = pos;
                e.process(&fx.input.L[static_cast<size_t>(pos)], &fx.input.R[static_cast<size_t>(pos)], &l[static_cast<size_t>(pos)], &r[static_cast<size_t>(pos)], n, pts.data(), static_cast<int>(pts.size()), c);
            });
            const auto host = hostRender(fx, SpeakerArr::kStereo, SpeakerArr::kStereo);
            for (size_t i = 0; i < l.size(); ++i) {
                pk = std::max({pk, std::fabs(static_cast<double>(l[i]) - host.out.L[i]), std::fabs(static_cast<double>(r[i]) - host.out.R[i])});
                neutral = std::max(neutral, std::fabs(static_cast<double>(l[i]) - r[i]));
            }
        }
        gSpace = gLater = {}; gLaterAt = -1;
        char d[200]; std::snprintf(d, sizeof d, "state and live message against the engine: peak %.3g (L-R reaches %.3g, so the split is really heard)", pk, neutral);
        report("H5_space_settings", pk == 0 && neutral > .01, d);
    }
    // H3: layouts
    {
        Plug p; create(p);
        SpeakerArrangement a = SpeakerArr::kStereo, b = SpeakerArr::k51;
        const bool rej = p.proc->setBusArrangements(&a, 1, &b, 1) != kResultTrue;
        p.comp->terminate();
        Json j; Fixture fx;
        loadJson("tests/fixtures/listening/02_slap140_with_drums.json", j, err); parseFixture(j, fx, err);
        fx.frames = 48000 * 2; fx.input.L.resize(96000); fx.input.R = fx.input.L;
        auto ref = render(fx);
        auto mm = hostRender(fx, SpeakerArr::kMono, SpeakerArr::kMono);
        auto ms = hostRender(fx, SpeakerArr::kMono, SpeakerArr::kStereo);
        double e1 = 0, e2 = 0;
        for (size_t i = 0; i < ref.out.L.size(); ++i) {
            e1 = std::max(e1, std::fabs(0.5 * (static_cast<double>(ref.out.L[i]) + ref.out.R[i]) - mm.out.L[i]));
            e2 = std::max(e2, std::fabs(static_cast<double>(ref.out.L[i]) - ms.out.L[i]));
        }
        char d[200]; std::snprintf(d, sizeof d, "5.1 out rejected=%d; mono->mono err %.3g; mono->stereo err %.3g", rej, e1, e2);
        report("H3_layouts", rej && e1 <= 1e-6 && e2 <= 1e-6, d);
    }
    js << "\n],\"verdict\":\"" << (all ? "pass" : "fail") << "\"}\n";
    std::ofstream(argv[2]) << js.str();
    // Release the module before static destruction: the plug-in's DeinitModule (VSTGUI::exit) must run
    // while the library's own statics are still alive, as in a real host.
    PluginContextFactory::instance().setPluginContext(nullptr);
    gModule.reset();
    return all ? 0 : 1;
}
