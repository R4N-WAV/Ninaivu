#include "wav.hpp"
#include <cstdint>
#include <cstring>
#include <fstream>
namespace nnvtool {
static void w32(std::ofstream& f, uint32_t v) { f.write(reinterpret_cast<const char*>(&v), 4); }
static void w16(std::ofstream& f, uint16_t v) { f.write(reinterpret_cast<const char*>(&v), 2); }
bool writeWav(const std::string& path, const Audio& a) {
    std::ofstream f(path, std::ios::binary);
    if (!f) return false;
    const uint32_t n = static_cast<uint32_t>(a.frames());
    const uint32_t data = n * 2 * 4;
    f.write("RIFF", 4); w32(f, 36 + data); f.write("WAVE", 4);
    f.write("fmt ", 4); w32(f, 16); w16(f, 3); w16(f, 2); w32(f, static_cast<uint32_t>(a.rate));
    w32(f, static_cast<uint32_t>(a.rate) * 8); w16(f, 8); w16(f, 32);
    f.write("data", 4); w32(f, data);
    for (uint32_t i = 0; i < n; ++i) { f.write(reinterpret_cast<const char*>(&a.L[i]), 4); f.write(reinterpret_cast<const char*>(&a.R[i]), 4); }
    return static_cast<bool>(f);
}
bool readWav(const std::string& path, Audio& a, std::string& err) {
    std::ifstream f(path, std::ios::binary);
    if (!f) { err = "cannot open " + path; return false; }
    std::vector<char> b((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (b.size() < 12 || std::memcmp(b.data(), "RIFF", 4) || std::memcmp(b.data() + 8, "WAVE", 4)) { err = "not RIFF/WAVE"; return false; }
    size_t p = 12; uint16_t fmt = 0, ch = 0, bits = 0; uint32_t rate = 0; const char* data = nullptr; uint32_t dlen = 0;
    auto rd16 = [&](size_t q) { uint16_t v; std::memcpy(&v, b.data() + q, 2); return v; };
    auto rd32 = [&](size_t q) { uint32_t v; std::memcpy(&v, b.data() + q, 4); return v; };
    while (p + 8 <= b.size()) {
        const uint32_t len = rd32(p + 4);
        if (!std::memcmp(b.data() + p, "fmt ", 4)) { fmt = rd16(p + 8); ch = rd16(p + 10); rate = rd32(p + 12); bits = rd16(p + 22); if (fmt == 0xFFFE) fmt = rd16(p + 32); }
        else if (!std::memcmp(b.data() + p, "data", 4)) { data = b.data() + p + 8; dlen = static_cast<uint32_t>(std::min<size_t>(len, b.size() - p - 8)); }
        p += 8 + len + (len & 1);
    }
    if (!data || ch == 0 || ch > 2) { err = "unsupported layout"; return false; }
    const int bps = bits / 8; const size_t n = dlen / (bps * ch);
    a.rate = rate; a.L.resize(n); a.R.resize(n);
    for (size_t i = 0; i < n; ++i) for (int c = 0; c < ch; ++c) {
        const char* s = data + (i * ch + c) * bps; float v = 0;
        if (fmt == 3 && bits == 32) std::memcpy(&v, s, 4);
        else if (fmt == 1 && bits == 16) { int16_t x; std::memcpy(&x, s, 2); v = x / 32768.0f; }
        else if (fmt == 1 && bits == 24) { int32_t x = (static_cast<uint8_t>(s[0]) | (static_cast<uint8_t>(s[1]) << 8) | (static_cast<int8_t>(s[2]) << 16)); v = x / 8388608.0f; }
        else if (fmt == 1 && bits == 32) { int32_t x; std::memcpy(&x, s, 4); v = static_cast<float>(x / 2147483648.0); }
        else { err = "unsupported sample format"; return false; }
        (c == 0 ? a.L : a.R)[i] = v;
    }
    if (ch == 1) a.R = a.L;
    return true;
}
}
