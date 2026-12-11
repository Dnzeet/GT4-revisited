#pragma once

// Compressor surge flutter when a boosted engine's throttle closes abruptly after high spool.

#include <algorithm>
#include <cmath>

namespace gt4r::race {

class TurboFlutter {
public:
    struct Input {
        float pedal = 0;
        float spool = 0;
        bool turbo = false;
        float power_ps = 0;
    };

    struct Output {
        bool active = false;
        float spool_hold = 0;
        float level_mul = 1.0f;
        float pitch_mul = 1.0f;
    };

    void reset() { *this = TurboFlutter{}; }
    bool active() const { return active_; }

    Output step(const Input& in, float dt = 1.0f / 60.0f) {
        const float pedal = std::clamp(in.pedal, 0.0f, 1.0f);
        const bool able = in.turbo && (in.power_ps <= 0.0f || in.power_ps >= 90.0f);

        if (pedal > 0.6f) hard_ = 0.4f;
        else hard_ = std::max(0.0f, hard_ - dt);

        if (!active_ && hard_ > 0.0f && pedal < 0.25f) {
            hard_ = 0.0f;
            if (able && in.spool >= 0.5f) {
                const float grade = in.power_ps > 0.0f ? smooth(90.0f, 600.0f, in.power_ps) : 0.5f;
                strength_ = std::clamp(in.spool * (0.7f + 0.6f * grade), 0.0f, 1.0f);
                duration_ = 0.3f + 0.6f * strength_;
                hold_ = in.spool;
                time_ = 0.0f;
                phase_ = 0.0f;
                active_ = true;
            }
        }

        if (!active_) return Output{};
        if (pedal > 0.4f || !able) {
            active_ = false;
            return Output{};
        }

        time_ += dt;
        if (time_ >= duration_) {
            active_ = false;
            return Output{};
        }

        const float u = time_ / duration_;
        phase_ += (14.0f - 7.0f * u) * dt;
        phase_ -= std::floor(phase_);
        constexpr float kTwoPi = 6.28318530718f;
        const float wave = 0.5f - 0.5f * std::cos(kTwoPi * phase_);
        const float depth = (0.35f + 0.40f * strength_) * (1.0f - 0.6f * u);
        return Output{true, hold_ * (1.0f - 0.8f * u), 1.0f - depth * wave, 1.0f - 0.08f * u};
    }

private:
    static float smooth(float a, float b, float x) {
        const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    }

    float hard_ = 0.0f;
    float strength_ = 0.0f;
    float duration_ = 0.0f;
    float hold_ = 0.0f;
    float time_ = 0.0f;
    float phase_ = 0.0f;
    bool active_ = false;
};

} // namespace gt4r::race
