// The one-line text field of the value entry: text, caret and selection. No GUI dependency, so it is unit-tested.
#pragma once
#include <algorithm>
#include <cstdint>
#include <string>

namespace nnv::vst {

class EntryEdit {
public:
    static constexpr size_t kMax = 64;   // characters

    void open(const std::string& utf8) { t_ = decode(utf8); t_.resize(std::min(t_.size(), kMax)); a_ = 0; c_ = t_.size(); }
    std::string text() const { return encode(t_, 0, t_.size()); }
    std::string before() const { return encode(t_, 0, std::min(a_, c_)); }
    std::string selected() const { return encode(t_, std::min(a_, c_), std::max(a_, c_)); }
    size_t caret() const { return c_; }
    bool hasSelection() const { return a_ != c_; }
    std::string beforeCaret() const { return encode(t_, 0, c_); }

    void selectAll() { a_ = 0; c_ = t_.size(); }
    void left(bool extend) { if (!extend && a_ != c_) c_ = std::min(a_, c_); else if (c_ > 0) --c_; if (!extend) a_ = c_; }
    void right(bool extend) { if (!extend && a_ != c_) c_ = std::max(a_, c_); else if (c_ < t_.size()) ++c_; if (!extend) a_ = c_; }
    void home(bool extend) { c_ = 0; if (!extend) a_ = c_; }
    void end(bool extend) { c_ = t_.size(); if (!extend) a_ = c_; }
    void backspace() { if (a_ == c_ && c_ > 0) --c_; cut(); }
    void del() { if (a_ == c_ && c_ < t_.size()) ++c_; cut(); }
    // Typed or pasted text replaces the selection. Refused whole (nothing changes) when it holds a line break or another
    // control character, or when the result would be longer than kMax.
    bool insert(const std::string& utf8) {
        std::u32string s = decode(utf8);
        for (char32_t ch : s) if (ch < 32 || ch == 127 || ch == 0x85 || ch == 0x2028 || ch == 0x2029 || ch == 0xFFFD) return false;
        const size_t sel = std::max(a_, c_) - std::min(a_, c_);
        if (t_.size() - sel + s.size() > kMax) return false;
        cut();
        t_.insert(c_, s);
        a_ = c_ = c_ + s.size();
        return true;
    }

private:
    void cut() {
        const size_t lo = std::min(a_, c_), hi = std::max(a_, c_);
        t_.erase(lo, hi - lo);
        a_ = c_ = lo;
    }
    static std::u32string decode(const std::string& s) {
        std::u32string o;
        for (size_t i = 0; i < s.size();) {
            const auto b = static_cast<unsigned char>(s[i]);
            const int n = b < 0x80 ? 1 : (b >> 5) == 6 ? 2 : (b >> 4) == 14 ? 3 : (b >> 3) == 30 ? 4 : 0;
            char32_t v = n == 1 ? b : n == 2 ? b & 31u : n == 3 ? b & 15u : n == 4 ? b & 7u : 0xFFFDu;
            bool ok = n > 0 && i + static_cast<size_t>(n) <= s.size();
            for (int k = 1; ok && k < n; ++k) {
                const auto q = static_cast<unsigned char>(s[i + static_cast<size_t>(k)]);
                if ((q >> 6) != 2) ok = false;
                v = (v << 6) | (q & 63u);
            }
            o += ok ? v : char32_t(0xFFFD);
            i += ok ? static_cast<size_t>(n) : 1;
        }
        return o;
    }
    static std::string encode(const std::u32string& t, size_t from, size_t to) {
        std::string o;
        for (size_t i = from; i < to; ++i) {
            const char32_t v = t[i];
            if (v < 0x80) o += static_cast<char>(v);
            else if (v < 0x800) { o += static_cast<char>(0xC0 | (v >> 6)); o += static_cast<char>(0x80 | (v & 63)); }
            else if (v < 0x10000) { o += static_cast<char>(0xE0 | (v >> 12)); o += static_cast<char>(0x80 | ((v >> 6) & 63)); o += static_cast<char>(0x80 | (v & 63)); }
            else { o += static_cast<char>(0xF0 | (v >> 18)); o += static_cast<char>(0x80 | ((v >> 12) & 63)); o += static_cast<char>(0x80 | ((v >> 6) & 63)); o += static_cast<char>(0x80 | (v & 63)); }
        }
        return o;
    }
    std::u32string t_;
    size_t a_ = 0, c_ = 0;   // anchor and caret
};

} // namespace nnv::vst
