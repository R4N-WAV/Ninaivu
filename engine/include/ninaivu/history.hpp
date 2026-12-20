// Causal single-channel history with mirrored guard region (§04.2, §11.1).
// Reads of up to kGuard contiguous samples never wrap, so there is no per-tap modulo.
// Logical invalidation is O(1): any absolute index below validFrom reads as zero.
#pragma once
#include <cstdint>
#include <cstring>
#include <vector>

namespace nnv {

class History {
public:
    static constexpr int kGuard = 64;

    void allocate(int capacity) {
        cap_ = capacity;
        buf_.assign(static_cast<size_t>(capacity + kGuard), 0.0f);
        count_ = 0;
        validFrom_ = 0;
    }
    int capacity() const { return cap_; }
    size_t bytes() const { return buf_.capacity() * sizeof(float); }

    // Absolute index of the next sample to be written.
    int64_t writeIndex() const { return count_; }
    int64_t validFrom() const { return validFrom_; }

    // O(1) invalidation. Also used to restart the absolute clock at 0 on hard reset.
    void invalidate() { validFrom_ = count_; }
    void hardReset() { count_ = 0; validFrom_ = 0; }

    void write(float x) {
        const int p = static_cast<int>(count_ % cap_);
        buf_[static_cast<size_t>(p)] = x;
        if (p < kGuard) buf_[static_cast<size_t>(cap_ + p)] = x;
        ++count_;
    }

    // Single sample at absolute index (must satisfy idx < writeIndex()).
    float at(int64_t idx) const {
        if (idx < validFrom_ || idx >= count_ || idx < count_ - cap_) return 0.0f;
        return buf_[static_cast<size_t>(idx % cap_)];
    }

    // Pointer to `len` (<= kGuard) contiguous samples starting at absolute index `start`.
    // Returns nullptr if any of them is invalid; caller then uses gather().
    const float* span(int64_t start, int len) const {
        if (start < validFrom_ || start + len > count_ || start < count_ - cap_) return nullptr;
        return buf_.data() + (start % cap_);
    }
    // Safe gather with zeros for invalid indices.
    void gather(int64_t start, int len, float* out) const {
        for (int j = 0; j < len; ++j) out[j] = at(start + j);
    }

    // Four-point Lagrange cubic read at absolute position i + mu (offsets -1..2). §07.1.
    float cubic(int64_t i, double mu) const {
        float tmp[4];
        const float* s = span(i - 1, 4);
        if (!s) { gather(i - 1, 4, tmp); s = tmp; }
        const double m = mu;
        const double wm1 = -m * (m - 1.0) * (m - 2.0) / 6.0;
        const double w0 = (m + 1.0) * (m - 1.0) * (m - 2.0) / 2.0;
        const double w1 = -(m + 1.0) * m * (m - 2.0) / 2.0;
        const double w2 = (m + 1.0) * m * (m - 1.0) / 6.0;
        return static_cast<float>(wm1 * s[0] + w0 * s[1] + w1 * s[2] + w2 * s[3]);
    }

private:
    std::vector<float> buf_;
    int cap_ = 0;
    int64_t count_ = 0;
    int64_t validFrom_ = 0;
};

} // namespace nnv
