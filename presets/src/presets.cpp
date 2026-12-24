#include "ninaivu/presets.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <system_error>
#if defined(_WIN32)
#include <shlobj.h>
#include <windows.h>
#endif

namespace nnv::presets {
namespace fs = std::filesystem;

namespace {
constexpr const char* kExt = ".nnvpreset";
constexpr uint32_t kBypassId = 1; // never part of a preset: bypass belongs to the host and the bar

std::string utf8(const fs::path& p) { const auto u = p.u8string(); return std::string(u.begin(), u.end()); }
fs::path fromUtf8(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }

fs::path homeDir() {
    if (const char* h = std::getenv("HOME")) return fs::path(h);
    return fs::temp_directory_path();
}
#if defined(_WIN32)
fs::path knownFolder(REFKNOWNFOLDERID id) {
    PWSTR p = nullptr;
    fs::path r;
    if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &p))) r = fs::path(p);
    CoTaskMemFree(p);
    return r;
}
#endif
} // namespace

fs::path defaultUserDir() {
#if defined(_WIN32)
    return knownFolder(FOLDERID_Documents) / "4 Audio" / "Ninaivu" / "Presets";
#else
    return homeDir() / "Documents" / "4 Audio" / "Ninaivu" / "Presets";
#endif
}

fs::path defaultSettingsDir() {
#if defined(_WIN32)
    return knownFolder(FOLDERID_RoamingAppData) / "4 Audio" / "Ninaivu";
#else
    const char* x = std::getenv("XDG_CONFIG_HOME");
    return (x ? fs::path(x) : homeDir() / ".config") / "4 Audio" / "Ninaivu";
#endif
}

// ----------------------------------------------------------------------------------------------- factory banks
const std::vector<FactoryPreset>& factory() {
    // Physical units as on the face (ms, %, Hz, st). Division / mode / source / route / cartridge: list index.
    static const std::vector<FactoryPreset> f = {
        {"Init", "Slap", {}},
        {"Slap 1/32 Clean", "Slap", {{10, 0}, {11, 1}, {14, 4}, {18, 8}, {23, 22}}},
        {"Slap Driven", "Slap", {{14, 4}, {18, 60}, {23, 20}, {20, 9000}}},
        {"Slap Dual Wide", "Slap", {{10, 1}, {14, 4}, {15, 7}, {21, 70}, {23, 24}}},
        {"Slap Tight 1/64", "Slap", {{14, 1}, {18, 20}, {23, 18}}},
        {"Quarter Throw", "Throws", {{14, 13}, {17, 40}, {22, 60}, {23, 30}, {19, 200}, {20, 6000}}},
        {"Ping Pong Eighths", "Throws", {{10, 2}, {14, 10}, {17, 50}, {21, 40}, {23, 28}}},
        {"Dotted Eighth", "Throws", {{14, 11}, {17, 45}, {22, 40}, {23, 25}}},
        {"Long Tape Wash", "Throws", {{11, 0}, {12, 450}, {17, 70}, {18, 40}, {20, 4500}, {23, 30}}},
        {"Ripple Bloom", "Cartridges", {{14, 13}, {17, 35}, {23, 30}, {30, 1}, {31, 0}, {32, 70}}},
        {"Resonance A3 Ring", "Cartridges", {{14, 10}, {17, 30}, {23, 26}, {30, 1}, {31, 1}, {32, 55}, {110, 57}, {111, 1.5}}},
        {"Fold Backwards", "Cartridges", {{14, 13}, {17, 30}, {23, 30}, {30, 1}, {31, 2}, {32, 80}, {120, 100}}},
        {"Grain Cloud", "Cartridges", {{14, 13}, {17, 50}, {23, 30}, {30, 1}, {31, 3}, {32, 80}, {33, 1}, {131, 60}}},
        {"Pitch Down Stairs", "Cartridges", {{14, 13}, {17, 65}, {23, 32}, {30, 1}, {31, 4}, {32, 100}, {33, 1}, {140, -2}}},
        {"Octave Up Throw", "Cartridges", {{14, 13}, {17, 40}, {23, 28}, {30, 1}, {31, 4}, {32, 70}, {140, 12}}},
        // v0.2.0: one clear use for each cartridge, a slap to compare them with, and the same throw on both routes
        {"Tour 0 Tape Slap", "Cartridge Tour", {{14, 4}, {18, 45}, {19, 120}, {20, 9000}, {23, 24}}},
        {"Tour 1 Ripple Room Slap", "Cartridge Tour", {{14, 4}, {18, 35}, {19, 140}, {23, 28}, {30, 1}, {31, 0}, {32, 75}, {100, 90}, {101, 70}, {102, 60}}},
        {"Tour 2 Resonance A3 Halo", "Cartridge Tour", {{14, 10}, {17, 25}, {18, 30}, {19, 160}, {22, 35}, {23, 22}, {30, 1}, {31, 1}, {32, 60}, {110, 57}, {111, 0.9}, {112, 20}}},
        {"Tour 3 Fold Turnaround", "Cartridge Tour", {{14, 13}, {17, 30}, {18, 30}, {22, 30}, {23, 28}, {30, 1}, {31, 2}, {32, 100}, {120, 92}, {121, 215}, {122, 50}}},
        {"Tour 4 Grain Octave Dust", "Cartridge Tour", {{14, 13}, {17, 45}, {18, 25}, {19, 250}, {21, 70}, {22, 35}, {23, 26}, {30, 1}, {31, 3}, {32, 85}, {33, 1}, {130, 80}, {131, 65}, {132, 12}}},
        {"Tour 5 Pitch, Output Only", "Cartridge Tour", {{14, 13}, {17, 65}, {18, 20}, {23, 40}, {30, 1}, {31, 4}, {32, 100}, {33, 0}, {140, -2}, {142, 0}}},
        {"Tour 6 Pitch, In Feedback", "Cartridge Tour", {{14, 13}, {17, 65}, {18, 20}, {23, 40}, {30, 1}, {31, 4}, {32, 100}, {33, 1}, {140, -2}, {142, 0}}},
        // v0.4.0: the opened first echo around a centred voice, each beside its centred twin (same everything, no split).
        // Clean tape, cuts off, one echo: raise Feedback for more, every repeat keeps the same distance.
        {"Vocal Eighth Open", "Vocal Space", {{14, 10}, {15, 10}, {18, 0}, {19, 20}, {20, 20000}, {23, 50}}, {8.0, -2.85, true, false}},
        {"Vocal Eighth Center", "Vocal Space", {{14, 10}, {15, 10}, {18, 0}, {19, 20}, {20, 20000}, {23, 50}}, {0.0, -2.85, true, false}},
        {"Vocal Slap Open", "Vocal Space", {{14, 4}, {15, 4}, {18, 0}, {19, 20}, {20, 20000}, {23, 50}}, {4.0, -2.85, true, false}},
        {"Vocal Slap Center", "Vocal Space", {{14, 4}, {15, 4}, {18, 0}, {19, 20}, {20, 20000}, {23, 50}}, {0.0, -2.85, true, false}},
        {"Vocal Send Open", "Vocal Space", {{14, 10}, {15, 10}, {18, 0}, {19, 20}, {20, 20000}, {23, 100}}, {8.0, 0.0, true, false}},
        {"Grain Held Vowel", "Vocal Space", {{14, 10}, {15, 10}, {18, 0}, {19, 20}, {20, 20000}, {23, 50}, {30, 1}, {31, 3}, {32, 100}}, {0.0, -2.85, true, false}},
        {"Grain Moving Vowel", "Vocal Space", {{14, 10}, {15, 10}, {18, 0}, {19, 20}, {20, 20000}, {23, 50}, {30, 1}, {31, 3}, {32, 100}}, {0.0, -2.85, true, true}},
    };
    return f;
}

Snapshot factorySnapshot(const FactoryPreset& p) {
    Snapshot s = Snapshot::defaults();
    s.space = p.space;
    for (auto& [id, v] : p.physical) {
        const int i = paramIndex(id);
        if (i < 0) continue;
        const auto& d = desc(i);
        double u;
        if (d.domain == Domain::Enumerated || d.domain == Domain::Binary) u = v / d.steps;
        else u = toNormalized(d, v);
        s.norm[static_cast<size_t>(i)] = u;
    }
    return s;
}

// ----------------------------------------------------------------------------------------------- store
Store::Store(fs::path userDir, fs::path settingsDir) : userDir_(std::move(userDir)), settingsDir_(std::move(settingsDir)) { rescan(); }

bool Store::validName(const std::string& n) {
    if (n.empty() || n.size() > 64 || n.front() == ' ' || n.back() == ' ' || n.back() == '.') return false;
    for (unsigned char c : n)
        if (c < 32 || std::string("<>:\"/\\|?*").find(static_cast<char>(c)) != std::string::npos) return false;
    for (auto& f : factory()) if (n == f.name) return false;   // factory names are reserved
    return true;
}

void Store::rescan() {
    favourites_.clear();
    std::ifstream fav(settingsDir_ / "favourites.txt");
    for (std::string line; std::getline(fav, line);) if (!line.empty()) favourites_.push_back(line);
    auto isFav = [&](const std::string& n) { return std::find(favourites_.begin(), favourites_.end(), n) != favourites_.end(); };
    entries_.clear();
    for (auto& f : factory()) entries_.push_back({f.name, f.category, true, isFav(f.name)});
    std::vector<std::string> user;
    std::error_code ec;
    if (fs::is_directory(userDir_, ec))
        for (auto& e : fs::directory_iterator(userDir_, ec))
            if (e.is_regular_file(ec) && e.path().extension() == kExt) user.push_back(utf8(e.path().stem()));
    std::sort(user.begin(), user.end());
    for (auto& n : user) entries_.push_back({n, "User", false, isFav(n)});
}

std::vector<std::string> Store::factoryCategories() const {
    std::vector<std::string> c;
    for (auto& f : factory()) if (std::find(c.begin(), c.end(), f.category) == c.end()) c.push_back(f.category);
    return c;
}

const Entry* Store::find(const std::string& name) const {
    for (auto& e : entries_) if (e.name == name) return &e;
    return nullptr;
}

bool Store::load(const std::string& name, Snapshot& out) const {
    for (auto& f : factory())
        if (name == f.name) { out = factorySnapshot(f); return true; }
    std::ifstream in(userDir_ / fromUtf8(name + kExt), std::ios::binary);
    if (!in) return false;
    std::vector<uint8_t> b((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    Snapshot s;
    if (!decodeState(b.data(), b.size(), s)) return false;
    s.norm[static_cast<size_t>(paramIndex(kBypassId))] = 0.0;
    out = s;
    return true;
}

std::string Store::neighbour(const std::string& name, int dir) const {
    if (entries_.empty()) return name;
    int i = 0;
    for (size_t k = 0; k < entries_.size(); ++k) if (entries_[k].name == name) i = static_cast<int>(k);
    const int n = static_cast<int>(entries_.size());
    return entries_[static_cast<size_t>(((i + dir) % n + n) % n)].name;
}

bool Store::save(const std::string& name, const Snapshot& s, std::string* err) {
    if (!validName(name)) { if (err) *err = "invalid name"; return false; }
    std::error_code ec;
    fs::create_directories(userDir_, ec);
    Snapshot t = s;
    t.norm[static_cast<size_t>(paramIndex(kBypassId))] = 0.0;
    t.hasUi = false;
    const auto bytes = encodeState(t);
    const auto tmp = userDir_ / fromUtf8(name + kExt + ".tmp");
    {
        std::ofstream o(tmp, std::ios::binary | std::ios::trunc);
        if (!o) { if (err) *err = "cannot write " + utf8(userDir_); return false; }
        o.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (!o) { if (err) *err = "write failed"; return false; }
    }
    fs::rename(tmp, userDir_ / fromUtf8(name + kExt), ec);   // replace atomically
    if (ec) { if (err) *err = ec.message(); return false; }
    rescan();
    return true;
}

bool Store::rename(const std::string& from, const std::string& to, std::string* err) {
    const Entry* e = find(from);
    if (!e || e->factory) { if (err) *err = "factory presets cannot be renamed"; return false; }
    if (!validName(to) || find(to)) { if (err) *err = "invalid or existing name"; return false; }
    std::error_code ec;
    fs::rename(userDir_ / fromUtf8(from + kExt), userDir_ / fromUtf8(to + kExt), ec);
    if (ec) { if (err) *err = ec.message(); return false; }
    auto f = std::find(favourites_.begin(), favourites_.end(), from);
    if (f != favourites_.end()) { *f = to; saveFavourites(); }
    rescan();
    return true;
}

bool Store::remove(const std::string& name) {
    const Entry* e = find(name);
    if (!e || e->factory) return false;
    std::error_code ec;
    const bool ok = fs::remove(userDir_ / fromUtf8(name + kExt), ec);
    rescan();
    return ok;
}

void Store::setFavourite(const std::string& name, bool fav) {
    auto it = std::find(favourites_.begin(), favourites_.end(), name);
    if (fav && it == favourites_.end()) favourites_.push_back(name);
    if (!fav && it != favourites_.end()) favourites_.erase(it);
    saveFavourites();
    rescan();
}

void Store::saveFavourites() const {
    std::error_code ec;
    fs::create_directories(settingsDir_, ec);
    std::ofstream o(settingsDir_ / "favourites.txt", std::ios::trunc);
    for (auto& n : favourites_) o << n << "\n";
}

// ----------------------------------------------------------------------------------------------- session
void Session::loaded(const std::string& name, const Snapshot& s) {
    auto& sl = slot_[static_cast<size_t>(active_)];
    sl.name = name;
    sl.stored = s;
    sl.live = s;
}

bool Session::edited(const std::array<double, kNumParams>& live, SoundMode sound, const SpaceSettings& space) const {
    if (sound != stored().sound || space != stored().space) return true;
    const auto& st = stored().norm;
    for (int i = 0; i < kNumParams; ++i) {
        if (desc(i).id == kBypassId) continue;
        if (std::fabs(live[static_cast<size_t>(i)] - st[static_cast<size_t>(i)]) > 1e-6) return true;
    }
    return false;
}

const Snapshot& Session::switchTo(int slot, const std::array<double, kNumParams>& live, SoundMode sound, const SpaceSettings& space) {
    slot = slot ? 1 : 0;
    slot_[static_cast<size_t>(active_)].live.norm = live;
    slot_[static_cast<size_t>(active_)].live.sound = sound;
    slot_[static_cast<size_t>(active_)].live.space = space;
    active_ = slot;
    return slot_[static_cast<size_t>(active_)].live;
}

void Session::initial(const Snapshot& s) {
    for (auto& sl : slot_)
        if (sl.name == "Init") { sl.stored.sound = sl.live.sound = s.sound; sl.stored.space = sl.live.space = s.space; }
}

void Session::copy(const std::array<double, kNumParams>& live, SoundMode sound, const SpaceSettings& space) {
    Snapshot s = Snapshot::defaults();
    s.norm = live;
    s.sound = sound;
    s.space = space;
    clip_ = s;
}

} // namespace nnv::presets
