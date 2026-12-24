// NINAIVU presets: factory banks, user preset files, favourites, A/B slots, copy/paste (4 UI KIT top bar + menu).
// Non-real-time only (UI thread). No SDK or GUI dependency; std::filesystem for user files.
#pragma once
#include <ninaivu/state.hpp>
#include <array>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace nnv::presets {

struct Entry {
    std::string name, category;
    bool factory = true, favourite = false;
};

// Default locations (kit tokens/brand.json paths): Documents/4 Audio/Ninaivu/Presets and {appdata}/4 Audio/Ninaivu.
std::filesystem::path defaultUserDir();
std::filesystem::path defaultSettingsDir();

class Store {
public:
    Store(std::filesystem::path userDir, std::filesystem::path settingsDir);

    void rescan();                                             // re-read user files and favourites
    const std::vector<Entry>& entries() const { return entries_; }   // factory banks in order, then user (sorted)
    std::vector<std::string> factoryCategories() const;
    const Entry* find(const std::string& name) const;
    bool load(const std::string& name, Snapshot& out) const;  // false: unknown or unreadable
    // Neighbour in list order (wraps), for the bar's previous / next keys.
    std::string neighbour(const std::string& name, int dir) const;

    // user presets
    bool save(const std::string& name, const Snapshot&, std::string* err = nullptr);
    bool rename(const std::string& from, const std::string& to, std::string* err = nullptr);
    bool remove(const std::string& name);
    void setFavourite(const std::string& name, bool fav);
    const std::filesystem::path& userDir() const { return userDir_; }
    static bool validName(const std::string& name);

private:
    std::filesystem::path userDir_, settingsDir_;
    std::vector<Entry> entries_;
    std::vector<std::string> favourites_;
    void saveFavourites() const;
};

// Factory preset data: defaults plus overrides in physical units.
struct FactoryPreset {
    const char* name;
    const char* category;
    std::vector<std::pair<uint32_t, double>> physical;
    SpaceSettings space{};
};
const std::vector<FactoryPreset>& factory();
Snapshot factorySnapshot(const FactoryPreset&);

// What the bar shows and does: current preset, edited mark, A/B and the copy buffer.
class Session {
public:
    // The preset that was loaded into the active slot, and its stored values (for the edited mark and Revert).
    void loaded(const std::string& name, const Snapshot& s);
    const std::string& currentName() const { return slot_[static_cast<size_t>(active_)].name; }
    bool edited(const std::array<double, kNumParams>& live, SoundMode sound, const SpaceSettings& space = {}) const;
    const Snapshot& stored() const { return slot_[static_cast<size_t>(active_)].stored; }

    int activeSlot() const { return active_; }
    // Switch A/B: the live values are kept in the slot being left; returns the slot's state to apply.
    const Snapshot& switchTo(int slot, const std::array<double, kNumParams>& live, SoundMode sound, const SpaceSettings& space = {});
    void copy(const std::array<double, kNumParams>& live, SoundMode sound, const SpaceSettings& space = {});
    // Until something is loaded, both slots are the state the host restored (or a new instance).
    void initial(const Snapshot& s);
    bool canPaste() const { return clip_.has_value(); }
    std::optional<Snapshot> paste() const { return clip_; }

private:
    struct Slot { std::string name = "Init"; Snapshot stored = Snapshot::defaults(); Snapshot live = Snapshot::defaults(); };
    std::array<Slot, 2> slot_{};
    int active_ = 0;
    std::optional<Snapshot> clip_;
};

} // namespace nnv::presets
