// C bridge for the v0.4.0 measurement scripts (tools/space/*.py): the shipping engine with every new switch open.
// Not part of the product or of CTest.
#include <ninaivu/engine.hpp>
#include <chrono>
#include <vector>
using namespace nnv;

extern "C" {
struct Opts {
    int sound, block;
    double rate, bpm, drift;
    int bypassSplit, bypassLaw, bypassAlign, bypassMove;   // DiagnosticConfig switches
    double splitMs, trimDb;
    int calibrated, movement;
    int alignMode, alignRef, alignPitched, alignLevel;     // -1: product value
    double rippleQ, resCents, foldQ, grainPan, grainRight, apartMs; // NaN: product value
    int grainPaired;
    int probe;
};
struct Report { double maxTape, splitMs; long long quarantine, wetKnee, fbKnee, tailTerm; long long tried, taken; };

// ids/vals: normalized parameters; po/pid/pv: automation, offset-sorted, absolute. wet7 (optional): 7 doubles a sample:
// weight, net L/R/M, sum L/R/M of the grains. ret (optional): the centred echo b (L, R).
int nnv_run(const Opts* o, const uint32_t* ids, const double* vals, int nv, const float* l, const float* r, float* ol, float* orr, int n,
            const int32_t* po, const uint32_t* pid, const double* pv, int np, double* wet7, float* ret, Report* rep) {
    Engine e(static_cast<SoundMode>(o->sound));
    DiagnosticConfig dc;
    dc.driftScale = o->drift;
    dc.split = !o->bypassSplit; dc.mixLaw = !o->bypassLaw; dc.grainAlign = !o->bypassAlign; dc.movement = !o->bypassMove;
    e.setDiagnostics(dc);
    GrainAlign a;
    a.mode = o->alignMode < 0 ? GrainAlign::Long : static_cast<GrainAlign::Mode>(o->alignMode);
    if (o->alignRef >= 0) a.ref = static_cast<GrainAlign::Ref>(o->alignRef);
    if (o->alignLevel >= 0) a.level = o->alignLevel > 0;
    if (o->apartMs == o->apartMs) a.apartMs = o->apartMs;
    if (o->alignPitched >= 0) a.pitched = o->alignPitched > 0;
    if (o->alignMode >= 0 || o->alignRef >= 0 || o->alignPitched >= 0 || o->alignLevel >= 0 || o->apartMs == o->apartMs) e.setGrainAlign(a);
    MotionVoice m;
    auto put = [](double& d, double v) { if (v == v) d = v; };
    put(m.rippleQ, o->rippleQ); put(m.resCents, o->resCents); put(m.foldQ, o->foldQ); put(m.grainPan, o->grainPan); put(m.grainRight, o->grainRight);
    m.grainPaired = o->grainPaired != 0;
    e.setMotionVoice(m);
    e.enableGrainProbe(o->probe != 0);
    for (int i = 0; i < nv; ++i) e.setParamNormalized(ids[i], vals[i]);
    e.setSpace({o->splitMs, o->trimDb, o->calibrated != 0, o->movement != 0});
    if (!e.prepare({o->rate, o->block})) return 1;
    struct Sink : TraceSink {
        Engine* e; double* w; float* b; int64_t i = 0;
        void row(const TraceRow& t) override {
            if (b) { b[2 * i] = static_cast<float>(t.bL); b[2 * i + 1] = static_cast<float>(t.bR); }
            if (w) { const auto& p = e->grain().probe(); w[7 * i] = p.weight; for (int c = 0; c < 3; ++c) { w[7 * i + 1 + c] = p.net[c]; w[7 * i + 4 + c] = p.sum[c]; } }
        }
    } sink;
    sink.e = &e; sink.w = wet7; sink.b = ret;
    if (wet7 || ret) e.setTrace(&sink);
    std::vector<ParamPoint> pts;
    int k = 0;
    if (wet7 || ret) {   // one sample at a time, so quiet stretches (no trace row) keep their place
        for (int i = 0; i < n; ++i) {
            pts.clear();
            while (k < np && po[k] <= i) { pts.push_back({0, pid[k], pv[k]}); ++k; }
            sink.i = i;
            e.process(l + i, r + i, ol + i, orr + i, 1, pts.data(), static_cast<int>(pts.size()), {o->bpm, true, true, i, false});
        }
    } else for (int i = 0; i < n; i += o->block) {
        const int c = std::min(o->block, n - i);
        pts.clear();
        while (k < np && po[k] < i + c) { pts.push_back({po[k] - i, pid[k], pv[k]}); ++k; }
        e.process(l + i, r + i, ol + i, orr + i, c, pts.data(), static_cast<int>(pts.size()), {o->bpm, true, true, i, false});
    }
    const auto& d = e.diagnostics();
    if (rep) *rep = {d.maxTapeAbs, e.telemetry().splitMs, (long long)d.quarantines, (long long)d.emergencyWetKnee, (long long)d.feedbackKnee, (long long)d.tailTerminations,
                     (long long)e.grain().alignTried(), (long long)e.grain().alignTaken()};
    return 0;
}
double nnv_norm(uint32_t id, double phys) { return toNormalized(desc(paramIndex(id)), phys); }
}
