#include "ninaivu/state.hpp"
#include <cmath>
#include <cstring>

namespace nnv {

Snapshot Snapshot::defaults() {
    Snapshot s;
    for (int i = 0; i < kNumParams; ++i) s.norm[static_cast<size_t>(i)] = defaultNormalized(desc(i));
    return s;
}

namespace {
void put32(std::vector<uint8_t>& b, uint32_t v) { for (int i = 0; i < 4; ++i) b.push_back(static_cast<uint8_t>(v >> (8 * i))); }
void put64(std::vector<uint8_t>& b, double d) {
    uint64_t v;
    std::memcpy(&v, &d, 8);
    for (int i = 0; i < 8; ++i) b.push_back(static_cast<uint8_t>(v >> (8 * i)));
}
bool get32(const uint8_t* d, size_t n, size_t& p, uint32_t& v) {
    if (p + 4 > n) return false;
    v = 0;
    for (int i = 0; i < 4; ++i) v |= static_cast<uint32_t>(d[p + static_cast<size_t>(i)]) << (8 * i);
    p += 4;
    return true;
}
bool get64(const uint8_t* d, size_t n, size_t& p, double& out) {
    if (p + 8 > n) return false;
    uint64_t v = 0;
    for (int i = 0; i < 8; ++i) v |= static_cast<uint64_t>(d[p + static_cast<size_t>(i)]) << (8 * i);
    std::memcpy(&out, &v, 8);
    p += 8;
    return true;
}
} // namespace

std::vector<uint8_t> encodeState(const Snapshot& s) {
    std::vector<uint8_t> b;
    b.reserve(16 + 12 * (kNumParams + 5) + 20);
    const bool space = s.sound == SoundMode::Space;
    put32(b, kStateMagic);
    put32(b, kStateSchema);
    put32(b, static_cast<uint32_t>(kNumParams) + (space ? 5u : 1u));
    for (int i = 0; i < kNumParams; ++i) {
        put32(b, desc(i).id);
        put64(b, s.norm[static_cast<size_t>(i)]);
    }
    put32(b, kSoundRecordId);
    put64(b, static_cast<double>(s.sound));
    if (space) {
        put32(b, kSpaceSplitId); put64(b, s.space.splitMs);
        put32(b, kSpaceTrimId); put64(b, s.space.trimDb);
        put32(b, kSpaceLawId); put64(b, s.space.calibrated ? 1.0 : 0.0);
        put32(b, kSpaceMoveId); put64(b, s.space.movement ? 1.0 : 0.0);
    }
    // optional UI section: u32 size, then f64 scale, u32 bank focus
    put32(b, 12);
    put64(b, s.ui.scale);
    put32(b, s.ui.bankFocus);
    return b;
}

bool decodeState(const uint8_t* d, size_t n, Snapshot& out) {
    if (!d || n < 12 || n > kStateMaxBytes) return false;
    size_t p = 0;
    uint32_t magic, schema, count;
    if (!get32(d, n, p, magic) || magic != kStateMagic) return false;
    if (!get32(d, n, p, schema) || schema != kStateSchema) return false;
    if (!get32(d, n, p, count) || count > kStateMaxCount) return false;
    Snapshot s = Snapshot::defaults(); // missing known fields default
    s.sound = SoundMode::Legacy;       // no record: written by v0.1.0
    bool badSwitch = false;
    for (uint32_t k = 0; k < count; ++k) {
        uint32_t id;
        double v;
        if (!get32(d, n, p, id) || !get64(d, n, p, v)) return false; // truncated
        if (!std::isfinite(v)) return false;                           // nonfinite: reject all
        if (id == kSoundRecordId) {
            if (v != 0.0 && v != 1.0 && v != 2.0 && v != 3.0) return false;        // unknown marker: reject all
            s.sound = static_cast<SoundMode>(static_cast<int>(v));
            continue;
        }
        if (id == kSpaceSplitId) { s.space.splitMs = v; continue; }
        if (id == kSpaceTrimId) { s.space.trimDb = v; continue; }
        if (id == kSpaceLawId || id == kSpaceMoveId) {
            if (v != 0.0 && v != 1.0) badSwitch = true;
            (id == kSpaceLawId ? s.space.calibrated : s.space.movement) = v == 1.0;
            continue;
        }
        const int idx = paramIndex(id);
        if (idx < 0) continue;                                         // unknown IDs ignored
        s.norm[static_cast<size_t>(idx)] = v < 0.0 ? 0.0 : (v > 1.0 ? 1.0 : v); // last duplicate wins
    }
    if (s.sound == SoundMode::Space) {
        if (badSwitch || !s.space.valid()) return false;               // malformed settings: reject all
    } else {
        s.space = SpaceSettings{};
    }
    if (p < n) {
        uint32_t uiSize;
        if (!get32(d, n, p, uiSize) || uiSize > 1024 || p + uiSize > n) return false;
        if (uiSize >= 12) {
            double sc = 1.0;
            uint32_t bf = 0;
            size_t q = p;
            get64(d, n, q, sc);
            get32(d, n, q, bf);
            if (!std::isfinite(sc)) return false;
            s.ui.scale = sc < 0.75 ? 0.75 : (sc > 1.75 ? 1.75 : sc);
            s.ui.bankFocus = bf < 5 ? bf : 0;
            s.hasUi = true;
        }
        p += uiSize;
        if (p != n) return false; // trailing garbage
    }
    out = s;
    return true;
}

} // namespace nnv
