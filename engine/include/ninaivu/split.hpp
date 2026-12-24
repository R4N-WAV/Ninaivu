// Audible split of the Single echo: a second pair of reads from the same tape, L earlier and R later by the same amount,
// for the ear only. The centred read, the return and everything recorded never see it, so repeats keep the same
// distance instead of drifting apart. Pure position arithmetic; the engine owns tape, filters and kernels.
#pragma once
#include "dsp.hpp"
#include "transport.hpp"

namespace nnv {

class SplitPath {
public:
    struct Branch {
        double req = 0.0;               // requested R minus L, samples
        double guard = 96.0;            // smallest head delay the reads need
        double prev[2] = {0, 0}, prevEarly[2] = {0, 0};
        bool fresh = true, freshEarly = true;
    };

    void prepare(double F, double maxHead) {
        maxHead_ = maxHead;
        fadeLen_ = static_cast<int>(std::lround(0.020 * F));
        outInc_ = 1.0 / (0.010 * F);
        hard(0.0, 96.0);
    }
    // Known-empty history: start at the target, no transition.
    void hard(double req, double guard) {
        cur_ = Branch{};
        cur_.req = req;
        cur_.guard = guard;
        on_ = req > 0.0;
        fading_ = false;
        k_ = 0;
        out_ = 0.0;
        effective_ = 0.0;
    }
    bool on() const { return on_; }
    bool fading() const { return fading_; }
    double weight() const { return q_; }            // of the newer branch while fading
    double out() const { return raisedCos(out_); }  // 0: the split pair, 1: back on the centred read
    Branch& current() { return cur_; }
    Branch& next() { return next_; }
    double effective() const { return effective_; } // samples, R minus L

    // Once per sample, before any filter runs. Returns true when the path starts now (the caller copies the centred
    // filters, so it begins as an exact copy of the centred echo).
    bool tick(double req, double guard) {
        if (!on_) {
            if (req <= 0.0) return false;
            hard(0.0, guard);
            on_ = true;
            begin(req, guard);
            return true;
        }
        if (fading_) {
            if (++k_ >= fadeLen_) {              // the newer branch stands alone; the latest wish is taken up below
                cur_ = next_;
                fading_ = false;
            } else {
                q_ = 0.5 - 0.5 * std::cos(kPi * static_cast<double>(k_) / fadeLen_);
            }
        }
        if (!fading_ && (req != cur_.req || (req > 0.0 && guard != cur_.guard))) begin(req, guard);
        const bool home = req <= 0.0 && cur_.req <= 0.0 && !fading_;
        out_ = home ? out_ + outInc_ : std::max(0.0, out_ - outInc_);
        if (out_ >= 1.0) hard(0.0, guard);
        return false;
    }

    // R minus L that both ears can have at these head delays (samples, record latency included). One limit for the pair.
    double span(double req, double guard, double hL, double hR) const {
        const double jL = std::min(hL - guard, maxHead_ - hL), jR = std::min(hR - guard, maxHead_ - hR);
        return std::max(0.0, std::min(std::min(req, 0.70 * std::min(hL, hR)), 2.0 * std::min(jL, jR)));
    }
    void note(double e) { effective_ = e; }

private:
    void begin(double req, double guard) {
        next_ = Branch{};
        next_.req = req;
        next_.guard = guard;
        fading_ = true;
        k_ = 0;
        q_ = 0.0;
    }
    Branch cur_{}, next_{};
    bool on_ = false, fading_ = false;
    int k_ = 0, fadeLen_ = 960;
    double q_ = 0.0, out_ = 0.0, outInc_ = 0.0, maxHead_ = 0.0, effective_ = 0.0;
};

} // namespace nnv
