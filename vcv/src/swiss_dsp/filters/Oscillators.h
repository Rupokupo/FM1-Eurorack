#pragma once
#include <cmath>
#include <algorithm>

namespace swiss {

class BandlimitedOsc {
public:
    void Reset() { phase_ = 0.0f; tri_state_ = 0.0f; }

    // Advance phase and return alias-free Sawtooth (-1..1)
    float NextSaw(float freq, float sr) {
        float dt = std::clamp(freq / sr, 0.00001f, 0.48f);
        phase_ += dt;
        if (phase_ >= 1.0f) phase_ -= 1.0f;
        float saw = 2.0f * phase_ - 1.0f;
        return saw - PolyBlep(phase_, dt);
    }

    // Alias-free Pulse/Square with PWM (pw: 0.05..0.95), DC-compensated
    float PulseFromCurrentPhase(float dt, float pw = 0.5f) const {
        float w = std::clamp(pw, 0.05f, 0.95f);
        float p = (phase_ < w) ? 1.0f : -1.0f;
        p += PolyBlep(phase_, dt);
        float p2 = phase_ - w;
        if (p2 < 0.0f) p2 += 1.0f;
        p -= PolyBlep(p2, dt);
        // Kompensera inbyggd DC-offset fran pulsbredd
        return p - (2.0f * w - 1.0f);
    }

    // Alias-free Triangle via leaky integration of Square
    float TriangleFromCurrentPhase(float dt) {
        float sq = PulseFromCurrentPhase(dt, 0.5f);
        tri_state_ = 0.995f * tri_state_ + 4.0f * dt * sq;
        return std::clamp(tri_state_, -1.0f, 1.0f);
    }

    float Phase() const { return phase_; }

private:
    static float PolyBlep(float t, float dt) {
        if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
        if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
        return 0.0f;
    }

    float phase_ = 0.0f;
    float tri_state_ = 0.0f;
};

} // namespace swiss
