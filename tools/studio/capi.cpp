// C bridge for the v0.3.0 measurement scripts (tools/studio/*.py). Drives the shipping engine library; not part of the
// product or of CTest. Compiles against v0.2.0 as well (without -DNNV_STUDIO), so a baseline runs through the same code.
#include <ninaivu/engine.hpp>
#include <vector>
using namespace nnv;

extern "C" {
struct Opts {
    int sound;            // SoundMode
    double rate, bpm;
    int block;
    int record;           // RecordModel
    double drift;         // 0 frozen, 1 product
    int protect;          // return protection
    double studio[24];    // StudioVoice overrides, NaN = product value (see set())
};
struct Report { double maxTape, minEnergy; long long sanitize, fbKnee, wetKnee, quarantine, tailTerm, quietClears; int pitchP; long long bytes; };

#ifdef NNV_STUDIO
static void set(StudioVoice& v, const double* o) {
    double* f[] = {&v.law.t, &v.law.c, &v.law.t2, &v.law.c2, &v.law.w, &v.law.a, &v.law.h, &v.law.b, &v.law.join, &v.driveTopDb,
                   &v.loop.gain, &v.loop.lpHz, &v.loop.bellHz, &v.loop.bellQ, &v.loop.bellDb};
    for (size_t i = 0; i < sizeof f / sizeof *f; ++i) if (o[i] == o[i]) *f[i] = o[i];
    if (o[15] == o[15]) v.factor = static_cast<int>(o[15]);
    if (o[16] == o[16]) v.loop.enabled = o[16] != 0;
    if (o[17] == o[17]) v.shelfDb = o[17];
}
#endif

// ids/vals: normalized parameters. pts (optional): offset-sorted absolute automation points.
int nnv_render(const Opts* o, const uint32_t* ids, const double* vals, int nv, const float* l, const float* r, float* ol, float* orr,
               int n, const int32_t* po, const uint32_t* pid, const double* pv, int np, Report* rep) {
    Engine e(static_cast<SoundMode>(o->sound));
#ifdef NNV_STUDIO
    StudioVoice sv = e.studioVoice();
    set(sv, o->studio);
    e.setStudioVoice(sv);
#endif
    DiagnosticConfig dc;
    dc.record = static_cast<RecordModel>(o->record);
    dc.driftScale = o->drift;
    dc.returnProtection = o->protect != 0;
    e.setDiagnostics(dc);
    for (int i = 0; i < nv; ++i) e.setParamNormalized(ids[i], vals[i]);
    if (!e.prepare({o->rate, o->block})) return 1;
    std::vector<ParamPoint> pts;
    int k = 0;
    for (int i = 0; i < n; i += o->block) {
        const int m = std::min(o->block, n - i);
        pts.clear();
        while (k < np && po[k] < i + m) { pts.push_back({po[k] - i, pid[k], pv[k]}); ++k; }
        e.process(l + i, r + i, ol + i, orr + i, m, pts.data(), static_cast<int>(pts.size()), {o->bpm, true, true, i, false});
    }
    const auto& d = e.diagnostics();
    if (rep) *rep = {d.maxTapeAbs, d.minEnergyFactor, (long long)d.sanitizeClamps, (long long)d.feedbackKnee, (long long)d.emergencyWetKnee,
                     (long long)d.quarantines, (long long)d.tailTerminations, (long long)d.quietClears, e.pitchP(), (long long)e.privateBytes()};
    return 0;
}
double nnv_norm(uint32_t id, double phys) { return toNormalized(desc(paramIndex(id)), phys); }
}
