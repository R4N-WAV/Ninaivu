// VST3 boundary only: queue/offset translation, buses, context, state. All DSP lives in nnv::Engine.
#pragma once
#include "public.sdk/source/vst/vstaudioeffect.h"
#include "public.sdk/source/vst/utility/dataexchange.h"
#include <memory>
#include <ninaivu/engine.hpp>
#include <ninaivu/state.hpp>
#include <array>
#include <atomic>
#include <mutex>
#include <vector>

namespace nnv::vst {

class Processor : public Steinberg::Vst::AudioEffect {
public:
    Processor();
    static Steinberg::FUnknown* createInstance(void*) { return static_cast<Steinberg::Vst::IAudioProcessor*>(new Processor); }

    Steinberg::tresult PLUGIN_API initialize(Steinberg::FUnknown* context) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API setBusArrangements(Steinberg::Vst::SpeakerArrangement* inputs, Steinberg::int32 numIns,
                                                     Steinberg::Vst::SpeakerArrangement* outputs, Steinberg::int32 numOuts) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API canProcessSampleSize(Steinberg::int32 symbolicSampleSize) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API setupProcessing(Steinberg::Vst::ProcessSetup& setup) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API setActive(Steinberg::TBool state) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API process(Steinberg::Vst::ProcessData& data) SMTG_OVERRIDE;
    Steinberg::uint32 PLUGIN_API getLatencySamples() SMTG_OVERRIDE { return 0; }
    Steinberg::uint32 PLUGIN_API getTailSamples() SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API setState(Steinberg::IBStream* state) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API getState(Steinberg::IBStream* state) SMTG_OVERRIDE;
    // controller -> processor: a sound version together with the values it belongs to (presets, A/B, migration)
    Steinberg::tresult PLUGIN_API notify(Steinberg::Vst::IMessage* message) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API connect(Steinberg::Vst::IConnectionPoint* other) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API disconnect(Steinberg::Vst::IConnectionPoint* other) SMTG_OVERRIDE;

private:
    bool postSnapshot(const nnv::Snapshot& s);   // non-audio thread: hand over or apply at once
    bool postSpace(const nnv::SpaceSettings& s);
    static void claim(std::atomic<int>& box);
    void runEngine(const float* iL, const float* iR, float* oL, float* oR, int n, const nnv::Clock& clk);

    nnv::Engine engine_;
    bool prepared_ = false, active_ = false;
    double rate_ = 48000.0;
    // parameter points of the current call (fixed capacity, no allocation in process)
    static constexpr int kMaxPts = 4096;
    struct Pt { nnv::ParamPoint p; int seq; };
    std::array<Pt, kMaxPts> pts_{};
    int npts_ = 0;
    std::array<nnv::ParamPoint, kMaxPts + nnv::kNumParams> chunkPts_{};
    std::vector<float> scratchL_, scratchR_, monoIn_;
    // state mailbox (non-audio writer, audio reader). 0 empty, 1 writing, 2 ready, 3 reading
    std::atomic<int> mailbox_{0};
    std::array<double, nnv::kNumParams> pendingNorm_{};
    nnv::SoundMode pendingSound_ = nnv::kCurrentSound;
    nnv::SpaceSettings pendingSpace_{};
    // the space settings alone, changed while playing: their own slot, same protocol
    std::atomic<int> spaceBox_{0};
    nnv::SpaceSettings liveSpace_{};
    std::mutex spaceMirrorMx_;              // host and UI threads only, never the audio thread
    nnv::SpaceSettings spaceMirror_{};
    std::atomic<int> soundMirror_{static_cast<int>(nnv::kCurrentSound)};
    std::array<std::atomic<double>, nnv::kNumParams> mirror_{};
    // transport tracking
    bool wasPlaying_ = false;
    Steinberg::int64 expectedPos_ = 0;
    int outChannels_ = 2, inChannels_ = 2;
    // display telemetry via the host data exchange (or its message fallback); never logs or blocks
    std::unique_ptr<Steinberg::Vst::DataExchangeHandler> dx_;
    Steinberg::Vst::ProcessSetup setup_{};
    int64_t teleCountdown_ = 0;
};

} // namespace nnv::vst
