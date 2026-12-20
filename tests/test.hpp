// Minimal test registry. Each case records measured values so evidence files show the numbers,
// not just pass/fail.
#pragma once
#include <cmath>
#include <cstdio>
#include <functional>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace nt {
struct Ctx {
    std::string name;
    bool ok = true;
    std::vector<std::string> failures;
    std::vector<std::pair<std::string, std::string>> metrics;
    void fail(const std::string& m) { ok = false; failures.push_back(m); std::fprintf(stderr, "  FAIL %s: %s\n", name.c_str(), m.c_str()); }
    void metric(const std::string& k, double v) { std::ostringstream s; s.precision(10); s << v; metrics.emplace_back(k, s.str()); }
    void note(const std::string& k, const std::string& v) { metrics.emplace_back(k, "\"" + v + "\""); }
    // records the value and checks lo <= v <= hi
    bool expectRange(const std::string& k, double v, double lo, double hi) {
        metric(k, v);
        if (!(v >= lo && v <= hi)) { std::ostringstream s; s.precision(10); s << k << "=" << v << " outside [" << lo << "," << hi << "]"; fail(s.str()); return false; }
        return true;
    }
    bool expect(bool c, const std::string& m) { if (!c) fail(m); return c; }
};
using Fn = std::function<void(Ctx&)>;
struct Case { std::string id, title; Fn fn; };
std::vector<Case>& registry();
struct Reg { Reg(const char* id, const char* title, Fn f) { registry().push_back({id, title, std::move(f)}); } };
// allocation hook control (alloc_hook.cpp)
void armAllocations(bool on);
long long allocationsWhileArmed();
}
#define NT_CAT2(a, b) a##b
#define NT_CAT(a, b) NT_CAT2(a, b)
#define TEST_CASE(id, title) static void NT_CAT(tc_, __LINE__)(nt::Ctx&); static nt::Reg NT_CAT(reg_, __LINE__)(id, title, NT_CAT(tc_, __LINE__)); static void NT_CAT(tc_, __LINE__)(nt::Ctx& t)
