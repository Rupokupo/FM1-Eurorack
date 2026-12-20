#pragma once
#include <cmath>
#include <algorithm>

namespace swiss {

struct TptOnePole {
    float s = 0.0f;
    void Reset() { s = 0.0f; }
    float ProcessLP(float x, float g) {
        float G = g / (1.0f + g);
        float v = (x - s) * G;
        float y = v + s;
        s = y + v;
        return y;
    }
    float ProcessHP(float x, float g) { return x - ProcessLP(x, g); }
};

// 1. TPT Ladder (Moog, System 100, Prophet-5, VCS3 18dB, TB-303) med komponenttolerans
class TptLadderFilter {
public:
    void Reset() { for (int i = 0; i < 4; ++i) p_[i].Reset(); }

    float Process(float in, float cut_hz, float sr, float res, float drive,
                  int poles = 4, float bass_comp = 0.35f, float tol = 0.015f) {
        float wc = std::clamp(cut_hz, 20.0f, sr * 0.44f);
        float g0 = std::tan(3.14159265f * wc / sr);
        // Subtil analog komponenttolerans mellan filterstegen
        float g1 = g0 * (1.0f + tol);
        float g2 = g0 * (1.0f - tol * 0.8f);
        float g3 = g0 * (1.0f + tol * 0.5f);

        float G = g0 / (1.0f + g0);
        float G2 = G * G, G3 = G2 * G, G4 = G3 * G;
        float k = std::clamp(res, 0.0f, 0.97f) * (poles == 3 ? 2.75f : 3.92f);

        float S = (poles == 3)
            ? (G2 * p_[0].s + G * p_[1].s + p_[2].s) / (1.0f + g0)
            : (G3 * p_[0].s + G2 * p_[1].s + G * p_[2].s + p_[3].s) / (1.0f + g0);
        float Gn = (poles == 3) ? G3 : G4;

        float u = (in * (1.0f + k * bass_comp) - k * std::tanh(S)) / (1.0f + k * Gn);
        u = std::tanh(u * drive);

        float y0 = p_[0].ProcessLP(u, g0);
        float y1 = p_[1].ProcessLP(y0, g1);
        float y2 = p_[2].ProcessLP(y1, g2);
        if (poles == 3) return y2;
        return p_[3].ProcessLP(y2, g3);
    }
private:
    TptOnePole p_[4];
};

// 2. ZDF Korg35 Sallen-Key HP + LP (MS-20 skrik & sub-punch)
class TptMs20Filter {
public:
    void Reset() { hp1_.Reset(); hp2_.Reset(); lp1_.Reset(); lp2_.Reset(); }

    float Process(float in, float lp_hz, float hp_hz, float sr, float res, float drive) {
        float gh = std::tan(3.14159265f * std::clamp(hp_hz, 20.0f, sr * 0.38f) / sr);
        float gl = std::tan(3.14159265f * std::clamp(lp_hz, 25.0f, sr * 0.44f) / sr);
        float kh = std::clamp(res * 0.75f, 0.0f, 0.88f) * 1.85f;
        float kl = std::clamp(res, 0.0f, 0.98f) * 2.15f;

        // HP med resonant bas-boost
        float h1 = hp1_.ProcessHP(in + std::tanh(hp2_.s * kh), gh);
        float hp_out = hp2_.ProcessHP(h1, gh);

        // LP med diodklippning i feedback
        float x = std::tanh(hp_out * drive);
        float fb = DiodeClip((lp1_.s - lp2_.s) * kl);
        float l1 = lp1_.ProcessLP(x + fb, gl);
        return lp2_.ProcessLP(l1, gl);
    }
private:
    static float DiodeClip(float x) {
        if (x > 0.32f) return 0.32f + std::tanh((x - 0.32f) * 2.2f) * 0.45f;
        if (x < -0.32f) return -0.32f + std::tanh((x + 0.32f) * 2.2f) * 0.45f;
        return x;
    }
    TptOnePole hp1_, hp2_, lp1_, lp2_;
};

} // namespace swiss
