// Presets for the 4 UI KIT top bar and Browser sheet: factory banks, user files, favourites, A/B, copy/paste.
#include "test.hpp"
#include <ninaivu/presets.hpp>
#include <filesystem>
#include <fstream>
#include <random>

using namespace nnv;
namespace fs = std::filesystem;

TEST_CASE("U01_presets", "Factory banks decode to valid values; user save/rename/delete; favourites; names validated") {
    const auto root = fs::temp_directory_path() / ("nnv_presets_test_" + std::to_string(std::random_device{}()));
    fs::remove_all(root);
    presets::Store st(root / "Presets", root / "Settings");
    t.expectRange("factory_count", static_cast<double>(presets::factory().size()), 12, 64);
    t.expect(st.factoryCategories() == std::vector<std::string>({"Slap", "Throws", "Cartridges", "Cartridge Tour"}), "bank order Slap, Throws, Cartridges, Cartridge Tour");
    bool allValid = true;
    for (auto& f : presets::factory()) {
        Snapshot s;
        if (!st.load(f.name, s)) allValid = false;
        for (auto& [id, v] : f.physical) if (paramIndex(id) < 0) allValid = false;
        for (double u : s.norm) if (!(u >= 0 && u <= 1)) allValid = false;
    }
    t.expect(allValid, "every factory preset loads with known IDs and values in [0,1]");
    Snapshot pd;
    st.load("Pitch Down Stairs", pd);
    t.expectRange("pitch_down_shift_st", toPhysical(desc(paramIndex(kPitchShift)), pd.norm[static_cast<size_t>(paramIndex(kPitchShift))]), -2, -2);
    t.expectRange("pitch_down_route_loop", pd.norm[static_cast<size_t>(paramIndex(kRoute))], 1, 1);
    // user presets
    Snapshot s = Snapshot::defaults();
    s.norm[static_cast<size_t>(paramIndex(kMix))] = 0.42;
    s.norm[static_cast<size_t>(paramIndex(kBypass))] = 1.0;
    t.expect(st.save("My Slap", s), "save user preset");
    t.expect(fs::exists(root / "Presets" / "My Slap.nnvpreset"), "file in the user folder");
    Snapshot r;
    t.expect(st.load("My Slap", r) && r.norm[static_cast<size_t>(paramIndex(kMix))] == 0.42, "user preset round-trips");
    t.expect(r.norm[static_cast<size_t>(paramIndex(kBypass))] == 0.0, "bypass is never stored in a preset");
    t.expect(!st.save("Init", s) && !st.save("a/b", s) && !st.save("", s), "factory names and invalid names rejected");
    t.expect(st.rename("My Slap", "Vox Slap") && st.find("Vox Slap") && !st.find("My Slap"), "rename");
    t.expect(!st.rename("Init", "X") && !st.remove("Init"), "factory presets cannot be renamed or deleted");
    st.setFavourite("Vox Slap", true);
    st.setFavourite("Quarter Throw", true);
    presets::Store st2(root / "Presets", root / "Settings");
    t.expect(st2.find("Vox Slap") && st2.find("Vox Slap")->favourite && st2.find("Quarter Throw")->favourite, "favourites persist");
    t.expect(st.entries().back().name == "Vox Slap" && st.entries().back().category == "User", "user presets listed after the banks");
    t.expect(st.neighbour("Init", -1) == "Vox Slap" && st.neighbour("Vox Slap", 1) == "Init", "previous/next wrap in list order");
    t.expect(st.remove("Vox Slap") && !st.find("Vox Slap"), "delete");
    // corrupted user file is ignored safely
    std::ofstream(root / "Presets" / "Broken.nnvpreset") << "junk";
    st.rescan();
    Snapshot b;
    t.expect(st.find("Broken") && !st.load("Broken", b), "unreadable preset listed but refused on load");
    fs::remove_all(root);
}

TEST_CASE("U02_session", "A/B slots keep their own state; copy/paste; edited mark; revert target") {
    presets::Session ss;
    Snapshot base = Snapshot::defaults();
    ss.loaded("Init", base);
    auto live = base.norm;
    t.expect(!ss.edited(live, SoundMode::Updated), "freshly loaded is not edited");
    live[static_cast<size_t>(paramIndex(kMix))] = 0.9;
    t.expect(ss.edited(live, SoundMode::Updated), "a change marks the preset edited");
    auto bypassOnly = base.norm;
    bypassOnly[static_cast<size_t>(paramIndex(kBypass))] = 1.0;
    t.expect(!ss.edited(bypassOnly, SoundMode::Updated), "bypass does not mark the preset edited");
    const Snapshot& b = ss.switchTo(1, live, SoundMode::Updated);
    t.expect(ss.activeSlot() == 1 && b.norm[static_cast<size_t>(paramIndex(kMix))] == base.norm[static_cast<size_t>(paramIndex(kMix))], "slot B starts from its own state");
    auto liveB = b.norm;
    liveB[static_cast<size_t>(paramIndex(kFeedback))] = 0.5;
    const Snapshot& a = ss.switchTo(0, liveB, SoundMode::Updated);
    t.expect(a.norm[static_cast<size_t>(paramIndex(kMix))] == 0.9, "slot A comes back with its edits");
    const Snapshot& b2 = ss.switchTo(1, a.norm, SoundMode::Updated);
    t.expect(b2.norm[static_cast<size_t>(paramIndex(kFeedback))] == 0.5, "slot B kept its edits");
    t.expect(!ss.canPaste(), "paste disabled until something is copied");
    ss.copy(b2.norm, SoundMode::Updated);
    t.expect(ss.canPaste() && ss.paste()->norm[static_cast<size_t>(paramIndex(kFeedback))] == 0.5, "copy then paste");
    t.expect(ss.stored().norm == base.norm, "revert target is the stored preset");
}
