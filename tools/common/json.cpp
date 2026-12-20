#include "json.hpp"
#include <cstdlib>
#include <fstream>
#include <sstream>
namespace nnvtool {
namespace {
struct P {
    const std::string& s; size_t i = 0; std::string err;
    void ws() { while (i < s.size() && (s[i] == ' ' || s[i] == '\n' || s[i] == '\t' || s[i] == '\r')) ++i; }
    bool val(Json& j) {
        ws(); if (i >= s.size()) { err = "eof"; return false; }
        char c = s[i];
        if (c == '{') { j.type = Json::Object; ++i; ws(); if (s[i] == '}') { ++i; return true; }
            for (;;) { Json k; if (!str(k)) return false; ws(); if (s[i++] != ':') { err = "expected :"; return false; }
                Json v; if (!val(v)) return false; j.obj.emplace_back(k.str, std::move(v)); ws();
                if (s[i] == ',') { ++i; continue; } if (s[i] == '}') { ++i; return true; } err = "expected , or }"; return false; } }
        if (c == '[') { j.type = Json::Array; ++i; ws(); if (s[i] == ']') { ++i; return true; }
            for (;;) { Json v; if (!val(v)) return false; j.arr.push_back(std::move(v)); ws();
                if (s[i] == ',') { ++i; continue; } if (s[i] == ']') { ++i; return true; } err = "expected , or ]"; return false; } }
        if (c == '"') return str(j);
        if (!s.compare(i, 4, "true")) { j.type = Json::Bool; j.b = true; i += 4; return true; }
        if (!s.compare(i, 5, "false")) { j.type = Json::Bool; j.b = false; i += 5; return true; }
        if (!s.compare(i, 4, "null")) { j.type = Json::Null; i += 4; return true; }
        char* e = nullptr; j.num = std::strtod(s.c_str() + i, &e); if (e == s.c_str() + i) { err = "bad value at " + std::to_string(i); return false; }
        j.type = Json::Number; i = static_cast<size_t>(e - s.c_str()); return true;
    }
    bool str(Json& j) {
        ws(); if (s[i] != '"') { err = "expected string"; return false; } ++i; j.type = Json::String;
        while (i < s.size() && s[i] != '"') { if (s[i] == '\\') { ++i; char e = s[i]; j.str += (e == 'n' ? '\n' : e == 't' ? '\t' : e); ++i; } else j.str += s[i++]; }
        ++i; return true;
    }
};
}
bool parseJson(const std::string& text, Json& out, std::string& err) { P p{text}; out = Json{}; if (!p.val(out)) { err = p.err; return false; } return true; }
bool loadJson(const std::string& path, Json& out, std::string& err) {
    std::ifstream f(path); if (!f) { err = "cannot open " + path; return false; }
    std::stringstream ss; ss << f.rdbuf(); return parseJson(ss.str(), out, err);
}
std::string jsonEscape(const std::string& s) { std::string o; for (char c : s) { if (c == '"' || c == '\\') o += '\\'; o += c; } return o; }
}
