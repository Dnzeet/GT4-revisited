#pragma once

// Exhaust temperature and fuel-unburned backfire model for realistic upshift, downshift, and lift-off overrun pops.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace gt4r::race {

class RealisticBackfire {
public:
    // Held on the limiter at or above this speed (m/s, about 150 km/h) in this gear or higher counts as a top speed.
    static constexpr float kCruiseSpeed = 42.0f;
    static constexpr int kCruiseGear = 4;
    // Deceleration pops are for a sudden lift-off from a hard, high-revving drive and for an aggressive downshift only: a
    // hard drive is the pedal past kHardPedal at revs past kHardRpm, a lift-off needs revs above kLiftRpm, and a downshift
    // revs above kDownshiftRpm (before or after the shift). An easy lift or an easy downshift at low revs pops nothing.
    static constexpr float kHardPedal = 0.80f;
    static constexpr float kHardRpm = 0.65f;
    static constexpr float kLiftRpm = 0.70f;
    static constexpr float kDownshiftRpm = 0.70f;

    struct Input {
        float pedal = 0;   // 0..1 driver throttle
        float rpm = 0;     // rpm / rev_limit
        float speed = 0;   // m/s
        int gear = 0;      // 0 neutral, 1+ forward
        int clutch = 1;    // 3 during shift
        bool boosted = false;
        float chance = 0;    // car table afterfire_chance
        float power_ps = 0;  // peak engine power in PS (0 = unknown)
        float rev_limit_rpm = 0; // engine rev limit in RPM (0 = unknown)
        float intensity = 1; // 0.6 low, 1.0 normal, 1.5 high
        bool limiter = false; // the rev limiter is cutting the engine
    };

    struct Output {
        int count = 0;
        std::array<float, 4> strength{};
        int flickers = 0;           // thin tip flames with no pop (held on the limiter at a top speed)
        float flicker_strength = 0; // 0..1
    };

    void reset() {
        const uint32_t s = seed_;
        *this = RealisticBackfire{};
        seed_ = s;
    }

    void set_seed(uint32_t s) { seed_ = s ? s : 0x9E3779B9u; }

    Output step(const Input& in, float dt) {
        Output out;
        const float grade = in.power_ps > 0.0f ? smooth(90.0f, 600.0f, in.power_ps) : 0.5f;
        const float punch = 0.7f + 0.6f * grade;
        const float rev_k = in.rev_limit_rpm > 0.0f ? std::clamp(7000.0f / in.rev_limit_rpm, 0.75f, 1.3f) : 1.0f;
        if (!initialized_) {
            prev_clutch_ = in.clutch;
            prev_gear_ = in.gear;
            initialized_ = true;
        }

        const float target = 0.15f + 0.85f * std::clamp(in.pedal, 0.0f, 1.0f) * std::min(std::max(in.rpm, 0.0f), 1.0f);
        const float tau = target > egt_ ? 1.5f : 3.5f;
        egt_ += (target - egt_) * std::min(dt / tau, 1.0f);
        shift_ = (1.0f - std::clamp(in.intensity, 0.5f, 1.5f)) * 0.2f;
        float heat = readiness();
        const float cap = chance_cap(in.chance, in.power_ps, in.boosted, in.intensity);

        if (in.pedal > kHardPedal && in.rpm > kHardRpm) loaded_ = 0.7f;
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
                if (in.pedal < 0.35f && r_ref > kDownshiftRpm && in.speed > 15.0f) {
                    const float rf = smooth(0.65f, 0.95f, r_ref);
                    const float prob = std::clamp(cap * heat * (0.5f + 0.5f * rf) * 1.1f, 0.0f, 1.0f);
                    if (randf() < prob) {
                        const int n = 2 + std::min(2, int(randf() * 3.0f));
                        const float s = heat * (0.5f + 0.5f * rf) * (0.4f + 0.6f * cap);
                        start_burst(n, s, 0.05f + randf() * 0.05f, 0.05f, 0.11f);
                    }
                }
            }
        }

        // The game's limiter engages at the rev limit and cuts out 500 rpm below it, so RPM swings when held
        // on the limiter; keep the limiter state for 0.3 s across the swing and fire pops while cutting or at the limit.
        const bool at_limit = in.limiter || in.rpm > 0.96f;
        if (in.pedal > 0.8f && at_limit) limiter_hold_ = 0.3f;
        else limiter_hold_ = std::max(0.0f, limiter_hold_ - dt);
        if (limiter_hold_ > 0.0f && in.pedal > 0.8f && in.gear > 0 && in.clutch != 3 && heat > 0.3f && cap > 0.0f) {
            limiter_time_ += dt;
            if (limiter_time_ > 0.12f) {
                if (at_limit) limiter_gap_ -= dt;
                if (limiter_gap_ <= 0.0f && at_limit) {
                    if (in.speed >= kCruiseSpeed && in.gear >= kCruiseGear) {
                        // Held on the limiter at a top speed (a straight, a high gear): no pops, a thin flame flickers at the
                        // tip now and then, with uneven gaps.
                        const float r = randf();
                        limiter_gap_ = (0.09f + r * randf() * 0.20f) * rev_k;
                        const float s = std::clamp(heat * (0.5f + 0.5f * cap), 0.0f, 1.0f);
                        if (s > 0.15f && randf() < 0.75f) {
                            out.flickers = 1;
                            out.flicker_strength = s;
                        }
                    } else {
                        limiter_gap_ = (0.05f + randf() * 0.07f) * rev_k;
                        const float s = std::clamp(heat * (0.45f + 0.55f * cap) * 0.8f, 0.0f, 1.0f);
                        if (s > 0.15f && randf() < 0.8f && out.count < 4) out.strength[size_t(out.count++)] = s;
                    }
                }
            }
        } else {
            limiter_time_ = 0.0f;
            limiter_gap_ = 0.0f;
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
            if (!lift_ && in.rpm > kLiftRpm && in.speed > 15.0f && in.gear > 0 && heat > 0.25f && cap > 0.0f) {
                lift_ = true;
                lift_wait_ = 0.08f + randf() * 0.07f;
                lift_gap_ = 0.0f;
                lift_time_ = 0.0f;
                lift_first_ = true;
            }
        }

        if (lift_) {
            if (in.pedal > 0.25f || in.rpm < 0.45f || in.gear <= 0 || in.speed < 8.0f || heat < 0.08f || lift_time_ > 3.0f) {
                lift_ = false;
            } else {
                if (in.boosted && lift_time_ < 1.5f) {
                    egt_ = std::max(egt_, 0.60f);
                    heat = readiness();
                }
                lift_time_ += dt;
                if (lift_wait_ > 0.0f) {
                    lift_wait_ -= dt;
                } else {
                    lift_gap_ -= dt;
                    if (lift_gap_ <= 0.0f) {
                        const float s = std::clamp(heat * smooth(0.55f, 0.90f, in.rpm) * (0.45f + 0.55f * cap) +
                                                       (in.boosted ? 0.12f * heat * cap : 0.0f),
                                                   0.0f, 1.0f);
                        if (s > 0.12f && (lift_first_ || randf() < 0.3f + 0.7f * s)) {
                            if (out.count < 4) out.strength[size_t(out.count++)] = s;
                            lift_first_ = false;
                            egt_ = std::min(1.0f, egt_ + (in.boosted ? 0.04f : 0.02f) * s);
                        }
                        const float r = randf();
                        lift_gap_ = (0.06f + r * r * 0.30f) * (1.6f - 0.9f * s) * (in.boosted ? 0.6f : 1.0f);
                    }
                }
            }
        }

        prev_clutch_ = in.clutch;
        prev_gear_ = in.gear;
        for (int i = 0; i < out.count; ++i) out.strength[size_t(i)] = std::clamp(out.strength[size_t(i)] * punch, 0.0f, 1.0f);
        out.flicker_strength = std::clamp(out.flicker_strength * punch, 0.0f, 1.0f);
        return out;
    }

    float egt() const { return egt_; }

private:
    float readiness() const { return smooth(0.35f + shift_, 0.80f + shift_, egt_); }

    static float chance_cap(float chance, float power_ps, bool boosted, float intensity) {
        const float level = std::clamp(intensity, 0.5f, 1.5f);
        if (power_ps > 0.0f && power_ps < 90.0f) return 0.0f;
        const float by_power = power_ps > 0.0f ? smooth(90.0f, 260.0f, power_ps) : 1.0f;
        float floor = boosted ? 0.45f * by_power : 0.0f;
        if (level > 1.2f) floor = std::max(floor, 0.25f * by_power);
        return std::clamp(std::max(chance, floor) * level / 0.75f, 0.0f, 1.0f);
    }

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
    float shift_ = 0.0f;
    float loaded_ = 0.0f;
    float limiter_hold_ = 0.0f;
    float limiter_time_ = 0.0f;
    float limiter_gap_ = 0.0f;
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
