// nnv_render --case fixtures/slap140.json --out evidence/slap140.wav [--trace evidence/slap140.csv] [--dry dry.wav]
#include "harness.hpp"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
using namespace nnvtool;

int main(int argc, char** argv) {
    std::string cas, out, trace, dry, summary;
    for (int i = 1; i < argc; ++i) {
        auto next = [&](std::string& s) { if (i + 1 < argc) s = argv[++i]; };
        if (!std::strcmp(argv[i], "--case")) next(cas);
        else if (!std::strcmp(argv[i], "--out")) next(out);
        else if (!std::strcmp(argv[i], "--trace")) next(trace);
        else if (!std::strcmp(argv[i], "--dry")) next(dry);
        else if (!std::strcmp(argv[i], "--summary")) next(summary);
        else if (!std::strcmp(argv[i], "--version")) { std::printf("%s\n", buildFingerprint().c_str()); return 0; }
    }
    if (cas.empty() || out.empty()) { std::fprintf(stderr, "usage: nnv_render --case f.json --out o.wav [--trace t.csv] [--dry d.wav] [--summary s.json]\n"); return 2; }
    Json j; std::string err;
    if (!loadJson(cas, j, err)) { std::fprintf(stderr, "fixture: %s\n", err.c_str()); return 2; }
    const auto slash = cas.find_last_of('/');
    Fixture fx;
    if (!parseFixture(j, fx, err, slash == std::string::npos ? "." : cas.substr(0, slash))) { std::fprintf(stderr, "fixture: %s\n", err.c_str()); return 2; }
    TraceCollector tc;
    RenderResult r = render(fx, trace.empty() ? nullptr : &tc);
    if (!writeWav(out, r.out)) { std::fprintf(stderr, "cannot write %s\n", out.c_str()); return 1; }
    if (!dry.empty()) writeWav(dry, fx.input);
    if (!trace.empty()) tc.writeCsv(trace);
    const auto& d = r.diag;
    char buf[2048];
    std::snprintf(buf, sizeof buf,
        "{\"build\":\"%s\",\"case\":\"%s\",\"frames\":%lld,\"rate\":%.1f,\"nonfiniteInput\":%llu,\"sanitizeClamps\":%llu,"
        "\"feedbackKnee\":%llu,\"emergencyWetKnee\":%llu,\"tailTerminations\":%llu,\"quarantines\":%llu,\"quietClears\":%llu,"
        "\"exchanges\":%llu,\"pitchOverruns\":%llu,\"pitchMinTimeSamples\":%llu,\"maxTapeAbs\":%.9g,\"minEnergyFactor\":%.9g,\"tempoFallback\":%s}\n",
        buildFingerprint().c_str(), jsonEscape(cas).c_str(), static_cast<long long>(fx.frames), fx.rate,
        (unsigned long long)d.nonfiniteInput, (unsigned long long)d.sanitizeClamps, (unsigned long long)d.feedbackKnee,
        (unsigned long long)d.emergencyWetKnee, (unsigned long long)d.tailTerminations, (unsigned long long)d.quarantines,
        (unsigned long long)d.quietClears, (unsigned long long)d.exchanges, (unsigned long long)d.pitchOverruns,
        (unsigned long long)d.pitchMinTimeSamples, d.maxTapeAbs, d.minEnergyFactor, d.tempoFallback ? "true" : "false");
    std::fputs(buf, stdout);
    if (!summary.empty()) { std::ofstream f(summary); f << buf; }
    return 0;
}
