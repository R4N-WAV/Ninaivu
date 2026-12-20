// Width (§06.2) and duck detector (§06.3).
#pragma once
#include "dsp.hpp"
#include <vector>

namespace nnv {

// Schroeder allpass cell y[n] = a x[n] + x[n-d] - a y[n-d].
class AllpassCell {
public:
    void prepare(int d, double a) {
        d_ = d < 1 ? 1 : d;
        a_ = a;
        xs_.assign(static_cast<size_t>(d_), 0.0);
        ys_.assign(static_cast<size_t>(d_), 0.0);
        p_ = 0;
    }
    void reset() {
        std::fill(xs_.begin(), xs_.end(), 0.0);
        std::fill(ys_.begin(), ys_.end(), 0.0);
        p_ = 0;
    }
    double tick(double x) {
        const double xd = xs_[static_cast<size_t>(p_)];
        const double yd = ys_[static_cast<size_t>(p_)];
        const double y = a_ * x + xd - a_ * yd;
        xs_[static_cast<size_t>(p_)] = x;
        ys_[static_cast<size_t>(p_)] = y;
        if (++p_ == d_) p_ = 0;
        return y;
    }
private:
    std::vector<double> xs_, ys_;
    int d_ = 1, p_ = 0;
    double a_ = 0.0;
};

class Width {
public:
    void prepare(double F) {
        static constexpr double A[3][2] = {{1.13, .47}, {2.71, -.53}, {4.37, .39}};
        static constexpr double B[3][2] = {{1.79, -.42}, {3.19, .51}, {5.03, -.36}};
        for (int i = 0; i < 3; ++i) {
            a_[i].prepare(static_cast<int>(std::lround(A[i][0] * F / 1000.0)), A[i][1]);
            b_[i].prepare(static_cast<int>(std::lround(B[i][0] * F / 1000.0)), B[i][1]);
        }
        kHp_ = FirstOrder::kFor(180.0, F);
        reset();
    }
    void reset() {
        hp_.reset();
        for (auto& c : a_) c.reset();
        for (auto& c : b_) c.reset();
    }
    // width in [0,1]; at exactly 0 returns the input exactly. Cascades always run (warm).
    void tick(double& L, double& R, double width) {
        const double M = 0.5 * (L + R);
        const double S = 0.5 * (L - R);
        double z = hp_.highpass(M, kHp_);
        double za = z, zb = z;
        for (auto& c : a_) za = c.tick(za);
        for (auto& c : b_) zb = c.tick(zb);
        if (width <= 0.0) return;
        const double Z = 0.5 * (za - zb);
        const double side = S + 0.65 * width * Z;
        L = M + side;
        R = M - side;
    }
private:
    FirstOrder hp_;
    double kHp_ = 0.0;
    AllpassCell a_[3], b_[3];
};

class Ducker {
public:
    void prepare(double F) {
        F_ = F;
        kHp_ = FirstOrder::kFor(110.0, F);
        kLp_ = FirstOrder::kFor(6000.0, F);
        env_.setTimes(0.004, 0.055, F);
        holdLen_ = static_cast<int>(std::lround(0.025 * F));
        attRed_ = std::exp(-1.0 / (F * 0.003));
        reset();
    }
    void reset() {
        for (auto& f : hp_) f.reset();
        for (auto& f : lp_) f.reset();
        env_.e = 0.0;
        held_ = 0.0;
        hold_ = 0;
        red_ = 0.0;
    }
    // Returns linear wet multiplier. Detector always runs. duck in [0,1].
    double tick(double xl, double xr, double duck) {
        const double l = lp_[0].lowpass(hp_[0].highpass(xl, kHp_), kLp_);
        const double r = lp_[1].lowpass(hp_[1].highpass(xr, kHp_), kLp_);
        const double d = std::max(l * l, r * r);
        const double e = env_.tick(d);
        const double lev = 10.0 * std::log10(std::max(e, 1e-12));
        const double u = clampd((lev + 45.0) / 27.0, 0.0, 1.0);
        const double presence = u * u * (3.0 - 2.0 * u);
        if (presence > held_) {
            held_ = presence;
            hold_ = holdLen_;
        } else if (hold_ > 0) {
            --hold_;
        } else {
            held_ = presence;
        }
        const double target = 18.0 * duck * held_;
        const double c = (target > red_) ? attRed_ : std::exp(-1.0 / (F_ * (0.085 + 0.115 * held_)));
        red_ = c * red_ + (1.0 - c) * target;
        if (duck <= 0.0 && red_ < 1e-9) { red_ = 0.0; return 1.0; }
        return std::pow(10.0, -red_ / 20.0);
    }
    double reductionDb() const { return red_; }
private:
    double F_ = 48000.0, kHp_ = 0.0, kLp_ = 0.0, attRed_ = 0.0;
    FirstOrder hp_[2], lp_[2];
    EnvFollower env_;
    double held_ = 0.0, red_ = 0.0;
    int hold_ = 0, holdLen_ = 0;
};

} // namespace nnv
