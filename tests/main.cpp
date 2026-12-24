#include "test.hpp"
#include <harness.hpp>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
namespace nt { std::vector<Case>& registry() { static std::vector<Case> r; return r; } }

static bool runOne(const nt::Case& c, const std::string& dir) {
    nt::Ctx t; t.name = c.id;
    const auto t0 = std::chrono::steady_clock::now();
    try { c.fn(t); } catch (const std::exception& e) { t.fail(std::string("exception: ") + e.what()); }
    const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::filesystem::create_directories(dir + "/results");
    std::ofstream f(dir + "/results/" + c.id + ".json");
    f << "{\"id\":\"" << c.id << "\",\"title\":\"" << nnvtool::jsonEscape(c.title) << "\",\"verdict\":\"" << (t.ok ? "pass" : "fail")
      << "\",\"seconds\":" << s << ",\"build\":\"" << nnvtool::jsonEscape(nnvtool::buildFingerprint()) << "\",\"metrics\":{";
    for (size_t i = 0; i < t.metrics.size(); ++i) f << (i ? "," : "") << "\"" << nnvtool::jsonEscape(t.metrics[i].first) << "\":" << t.metrics[i].second;
    f << "},\"failures\":[";
    for (size_t i = 0; i < t.failures.size(); ++i) f << (i ? "," : "") << "\"" << nnvtool::jsonEscape(t.failures[i]) << "\"";
    f << "]}\n";
    std::printf("%-6s %-40s %s (%.2fs)\n", t.ok ? "PASS" : "FAIL", c.id.c_str(), c.title.c_str(), s);
    return t.ok;
}

int main(int argc, char** argv) {
    std::string only, dir = NNV_EVIDENCE_DIR;
    bool list = false;
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--case") && i + 1 < argc) only = argv[++i];
        else if (!std::strcmp(argv[i], "--evidence") && i + 1 < argc) dir = argv[++i];
        else if (!std::strcmp(argv[i], "--list")) list = true;
        // which voice engines without an explicit one use: the whole suite runs on both
        else if (!std::strcmp(argv[i], "--sound") && i + 1 < argc) {
            const std::string s = argv[++i];
            nnv::Engine::defaultSound() = s == "legacy" ? nnv::SoundMode::Legacy : s == "updated" ? nnv::SoundMode::Updated : s == "studio" ? nnv::SoundMode::Studio : nnv::kCurrentSound;
        }
    }
    if (list) { for (auto& c : nt::registry()) std::printf("%s\n", c.id.c_str()); return 0; }
    int fails = 0, runs = 0;
    for (auto& c : nt::registry()) {
        if (!only.empty() && c.id != only) continue;
        ++runs;
        if (!runOne(c, dir)) ++fails;
    }
    if (runs == 0) { std::fprintf(stderr, "no case %s\n", only.c_str()); return 2; }
    return fails ? 1 : 0;
}
