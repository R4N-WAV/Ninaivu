// Non-real-time fixture runner shared by nnv_render, nnv_bench and the C++ tests (§15.0).
#pragma once
#include "json.hpp"
#include "wav.hpp"
#include <ninaivu/engine.hpp>
#include <functional>
#include <string>
#include <vector>

namespace nnvtool {

struct Event { int64_t sample; uint32_t id; double norm; bool ramp; };
struct TempoPoint { int64_t sample; double bpm; bool valid; };

struct Fixture {
    double rate = 48000;
    int64_t frames = 48000;
    std::vector<int> blocks{512};              // cycled partition; 0 entries mean zero-frame flushes
    std::vector<TempoPoint> tempo{{0, 120.0, true}};
    std::vector<std::pair<uint32_t, double>> params; // initial normalized values (applied before prepare/reset)
    std::vector<Event> events;                  // absolute sample, normalized
    nnv::DiagnosticConfig diag{};
    Audio input;                                // generated or loaded stimulus
    std::string description;
    bool densePoints = false;  // deliver ramps as exact per-sample points (bit-identical across partitions)
};

// Physical/label value -> normalized for an ID. Accepts labels for E/B ("Single", "Sync", "1/32", "LOOP", "Pitch", true).
bool toNorm(uint32_t id, const Json& v, double& out, std::string& err);
bool parseFixture(const Json& j, Fixture& fx, std::string& err, const std::string& baseDir = ".");

// Stimulus generators (double precision, deterministic).
void genImpulse(Audio& a, int64_t at, double peak);
void genSine(Audio& a, double freq, double peak, int64_t start, int64_t len, double fadeMs = 5.0);
void genNoise(Audio& a, double rms, uint32_t seed, int64_t start, int64_t len);
void genVoice(Audio& a, double f0, int64_t start, int64_t len, uint32_t seed); // synthetic vowel/consonant phrase
void genDrums(Audio& a, double bpm, int64_t start, int64_t len, uint32_t seed);

struct TraceCollector : nnv::TraceSink {
    std::vector<nnv::TraceRow> rows;
    void row(const nnv::TraceRow& r) override { rows.push_back(r); }
    bool writeCsv(const std::string& path) const;
};

struct RenderResult {
    Audio out;
    nnv::Diagnostics diag;
    std::vector<double> callbackSeconds; // per process() call (bench)
    std::vector<int> callbackFrames;
};

// Run the engine over the fixture. Events are re-encoded per block exactly as a host would deliver
// normalized curves (boundary values at block ends for ramps in progress).
RenderResult render(const Fixture& fx, nnv::TraceSink* trace = nullptr, bool timeCallbacks = false,
                    nnv::Engine* reuse = nullptr);

// Generic block driver: delivers exactly the per-block normalized points that render() uses.
// initial(id) must return the processor's starting normalized value for each id.
using BlockFn = std::function<void(int64_t pos, int n, const std::vector<nnv::ParamPoint>& pts, const nnv::Clock& clk)>;
void driveBlocks(const Fixture& fx, const std::function<double(uint32_t)>& initial, const BlockFn& fn);

std::string buildFingerprint();

} // namespace nnvtool
