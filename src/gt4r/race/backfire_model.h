#pragma once

// Exhaust temperature and fuel-unburned backfire model for realistic upshift, downshift, and lift-off overrun pops.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace gt4r::race {

class RealisticBackfire {
public:
    struct Input {
        float pedal = 0;   // 0..1 driver throttle
        float rpm = 0;     // rpm / rev_limit
        float speed = 0;   // m/s
        int gear = 0;      // 0 neutral, 1+ forward
        int clutch = 1;    // 3 during shift
        bool boosted = false;
        float chance = 0;  // car table afterfire_chance
    };

    struct Output {
        int count = 0;
        std::array<float, 4> strength{};
    };

    void reset() {
        const uint32_t s = seed_;
        *this = RealisticBackfire{};
        seed_ = s;
    }

    void set_seed(uint32_t s) { seed_ = s ? s : 0x9E3779B9u; }

    Output step(const Input& in, float dt) {
        Output out;
        if (!initialized_) {
            prev_clutch_ = in.clutch;
            prev_gear_ = in.gear;
            initialized_ = true;
        }

        const float target = 0.15f + 0.85f * std::clamp(in.pedal, 0.0f, 1.0f) * std::min(std::max(in.rpm, 0.0f), 1.0f);
        const float tau = target > egt_ ? 1.5f : 3.5f;
        egt_ += (target - egt_) * std::min(dt / tau, 1.0f);
        const float heat = smooth(0.35f, 0.80f, egt_);
        const float cap = std::clamp(std::max(in.chance, in.boosted ? 0.45f : 0.0f) / 0.75f, 0.0f, 1.0f);

        if (in.pedal > 0.55f && in.rpm > 0.45f) loaded_ = 0.8f;
        else loaded_ = std::max(0.0f, loaded_ - dt);

        if (in.clutch == 3 && prev_clutch_ != 3) {
            shift_pedal_ = in.pedal;
            shift_rpm_ = in.rpm;
            since_shift_ = 0.0f;
        } else {
            since_shift_ += dt;
        }

        if (in.gear != prev_gear_ && in.gear > 0 && prev_gear_ > 0) {
            const bool recent = since_shift_ < 0.8f;
            const float p_ref = recent ? std::max(shift_pedal_, in.pedal) : in.pedal;
            const float r_ref = recent ? std::max(shift_rpm_, in.rpm) : in.rpm;
            if (in.gear > prev_gear_) {
                if (p_ref > 0.85f && r_ref > 0.60f) {
                    const float rf = smooth(0.60f, 0.95f, r_ref);
                    const float prob = std::clamp(cap * heat * (0.4f + 0.6f * rf), 0.0f, 1.0f);
                    if (randf() < prob) {
                        const int n = 1 + (randf() < 0.35f * cap ? 1 : 0) + (in.boosted && randf() < 0.2f ? 1 : 0);
                        const float s = heat * (0.4f + 0.6f * rf) * (0.35f + 0.65f * cap);
                        start_burst(n, s, 0.03f + randf() * 0.03f, 0.04f, 0.08f);
                    }
                }
            } else {
                if (in.pedal < 0.35f && in.rpm > 0.50f && in.speed > 10.0f) {
                    const float rf = smooth(0.50f, 0.90f, in.rpm);
                    const float prob = std::clamp(cap * heat * (0.5f + 0.5f * rf) * 1.1f, 0.0f, 1.0f);
                    if (randf() < prob) {
                        const int n = 2 + std::min(2, int(randf() * 3.0f));
                        const float s = heat * (0.5f + 0.5f * rf) * (0.4f + 0.6f * cap);
                        start_burst(n, s, 0.05f + randf() * 0.05f, 0.05f, 0.11f);
                    }
                }
            }
        }

        if (burst_left_ > 0) {
            burst_wait_ -= dt;
            if (burst_wait_ <= 0.0f) {
                if (out.count < 4) out.strength[size_t(out.count++)] = std::clamp(burst_strength_, 0.0f, 1.0f);
                --burst_left_;
                burst_strength_ *= 0.82f;
                burst_wait_ = burst_gap_lo_ + randf() * (burst_gap_hi_ - burst_gap_lo_);
            }
        }

        if (loaded_ > 0.0f && in.pedal < 0.18f) {
            loaded_ = 0.0f;
            if (!lift_ && in.rpm > 0.55f && in.speed > 15.0f && in.gear > 0 && heat > 0.25f && cap > 0.0f) {
                lift_ = true;
                lift_wait_ = 0.08f + randf() * 0.07f;
                lift_gap_ = 0.0f;
                lift_time_ = 0.0f;
                lift_first_ = true;
            }
        }

        if (lift_) {
            if (in.pedal > 0.25f || in.rpm < 0.35f || in.gear <= 0 || in.speed < 8.0f || heat < 0.08f || lift_time_ > 3.0f) {
                lift_ = false;
            } else {
                lift_time_ += dt;
                if (lift_wait_ > 0.0f) {
                    lift_wait_ -= dt;
                } else {
                    lift_gap_ -= dt;
                    if (lift_gap_ <= 0.0f) {
                        const float s = std::clamp(heat * smooth(0.40f, 0.70f, in.rpm) * (0.45f + 0.55f * cap), 0.0f, 1.0f);
                        if (s > 0.12f && (lift_first_ || randf() < 0.3f + 0.7f * s)) {
                            if (out.count < 4) out.strength[size_t(out.count++)] = s;
                            lift_first_ = false;
                            egt_ = std::min(1.0f, egt_ + (in.boosted ? 0.04f : 0.02f) * s);
                        }
                        const float r = randf();
                        lift_gap_ = (0.06f + r * r * 0.30f) * (1.6f - 0.9f * s);
                    }
                }
            }
        }

        prev_clutch_ = in.clutch;
        prev_gear_ = in.gear;
        return out;
    }

    float egt() const { return egt_; }

private:
    static float smooth(float a, float b, float x) {
        const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    }

    float randf() {
        uint32_t x = seed_;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        seed_ = x ? x : 0x9E3779B9u;
        return float(seed_ >> 8) / float(1u << 24);
    }

    void start_burst(int count, float strength, float wait, float gap_lo, float gap_hi) {
        if (burst_left_ > 0 && strength <= burst_strength_) return;
        burst_left_ = count;
        burst_strength_ = strength;
        burst_wait_ = wait;
        burst_gap_lo_ = gap_lo;
        burst_gap_hi_ = gap_hi;
    }

    uint32_t seed_ = 0x9E3779B9u;
    float egt_ = 0.15f;
    float loaded_ = 0.0f;
    int prev_clutch_ = 1;
    int prev_gear_ = 0;
    bool initialized_ = false;
    float shift_pedal_ = 0.0f;
    float shift_rpm_ = 0.0f;
    float since_shift_ = 1.0f;
    int burst_left_ = 0;
    float burst_strength_ = 0.0f;
    float burst_wait_ = 0.0f;
    float burst_gap_lo_ = 0.04f;
    float burst_gap_hi_ = 0.08f;
    bool lift_ = false;
    float lift_wait_ = 0.0f;
    float lift_gap_ = 0.0f;
    float lift_time_ = 0.0f;
    bool lift_first_ = false;
};

} // namespace gt4r::race
