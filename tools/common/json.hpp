// Minimal JSON reader for harness fixtures (tools only, never linked into the plug-in).
#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>
namespace nnvtool {
struct Json {
    enum Type { Null, Bool, Number, String, Array, Object } type = Null;
    bool b = false; double num = 0; std::string str;
    std::vector<Json> arr; std::vector<std::pair<std::string, Json>> obj;
    const Json* get(const std::string& k) const { for (auto& kv : obj) if (kv.first == k) return &kv.second; return nullptr; }
    double numOr(const std::string& k, double d) const { auto* j = get(k); return (j && j->type == Number) ? j->num : (j && j->type == Bool ? (j->b ? 1 : 0) : d); }
    std::string strOr(const std::string& k, const std::string& d) const { auto* j = get(k); return (j && j->type == String) ? j->str : d; }
    bool boolOr(const std::string& k, bool d) const { auto* j = get(k); return (j && j->type == Bool) ? j->b : (j && j->type == Number ? j->num != 0 : d); }
};
bool parseJson(const std::string& text, Json& out, std::string& err);
bool loadJson(const std::string& path, Json& out, std::string& err);
std::string jsonEscape(const std::string& s);
}
