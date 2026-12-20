#pragma once
#include "../SynthVoice.h"
#include "../filters/DCBlocker.h"
#include "../filters/Oscillators.h"
#include <cmath>
#include <algorithm>

namespace swiss {

class WaspVoice : public SynthVoice {
public:
    void Init(float sample_rate) override {
        sr_ = sample_rate > 1000.0f ? sample_rate : 48000.0f;
        osc1_.Reset(); osc2_.Reset();
        env_ = 0.0f; s1_ = 0.0f; s2_ = 0.0f; post_lp_ = 0.0f; drift_ph_ = 0.17f;
        dc_.Init(sr_);
    }
    const char* GetName() const override { return "07. EDP WASP"; }
    int GetId() const override { return 6; }

    AudioFrame Process(const ControlState& ctrl, float ext_filt_in, float ext_vca_in) override {
        AudioFrame out;
        drift_ph_ += 0.23f / sr_;
        if (drift_ph_ >= 1.0f) drift_ph_ -= 1.0f;
        float drift = 1.0f + 0.0012f * std::sin(6.2831853f * drift_ph_);

        float freq = std::clamp(ctrl.pitch_hz * drift, 10.0f, sr_ * 0.45f);
        if (ctrl.octave_sub < 0) freq *= 0.5f;
        if (ctrl.octave_sub > 0) freq *= 2.0f;

        float saw1 = osc1_.NextSaw(freq, sr_);
        float sqr1 = osc1_.PulseFromCurrentPhase(freq / sr_, 0.48f);
        float vco1 = saw1 * (1.0f - ctrl.shape) + sqr1 * ctrl.shape;

        // Äkta EDP Wasp Dual-Oscillator: varm detunad 2:a VCO + sub-kropp via Macro
        float detune = 1.0035f + ctrl.macro * 0.0065f;
        float saw2 = osc2_.NextSaw(freq * detune, sr_);
        float sub2 = osc2_.PulseFromCurrentPhase((freq * detune) / sr_, 0.5f) * 0.45f;
        float vco_mix = vco1 * 0.78f + (saw2 * 0.55f + sub2 * 0.45f) * (0.18f + ctrl.macro * 0.48f);
        out.vco_out = std::clamp(std::tanh(vco_mix * 1.15f), -1.0f, 1.0f);

        if (ctrl.ping_trig) env_ = 1.0f;
        float target = ctrl.gate ? 1.0f : 0.0f;
        float dec_sec = 0.015f + ctrl.env_decay * ctrl.env_decay * 2.2f;
        env_ += (target - env_) * std::min(ctrl.gate ? (1.0f / (0.004f * sr_)) : (1.0f / (dec_sec * sr_)), 1.0f);
        out.env_out = std::clamp(env_, 0.0f, 1.0f);

        float filt_in = ctrl.ext_filter_in ? ext_filt_in : out.vco_out;
        float mod_cut = std::clamp(ctrl.cutoff + env_ * ctrl.att1_cut * 0.58f, 0.0f, 1.0f);
        float cut_hz = std::clamp(28.0f * std::pow(360.0f, mod_cut), 28.0f, sr_ * 0.40f);

        // 4x Oversampling i CMOS-filtret för silkeslen, gräddig analog resonans utan digitalt sandpapper!
        float os_sr = sr_ * 4.0f;
        float g = std::tan(3.14159265f * cut_hz / os_sr);
        float G = g / (1.0f + g);

        float drive = 0.85f + ctrl.drive_fold * 2.65f;
        float res = std::clamp(ctrl.resonance, 0.0f, 0.98f);
        float q = 0.55f + res * res * 7.2f;
        float bite = 0.75f + ctrl.macro * 1.15f;

        float sig_acc = 0.0f;
        for (int os = 0; os < 4; ++os) {
            float x = CmosCreamy(filt_in * drive, bite);
            float bp_fb = CmosCreamy(s1_ * q, 0.85f);
            float hp = (x - bp_fb - s2_) / (1.0f + G * (G + 1.0f));
            float v1 = hp * G;
            float bp = CmosCreamy(v1 + s1_, 0.72f);
            s1_ = bp + v1;
            float v2 = bp * G;
            float lp = v2 + s2_;
            s2_ = lp + v2;
            sig_acc += (ctrl.mode_type == 1) ? bp : (ctrl.mode_type == 2 ? hp : lp);
        }
        float sig = sig_acc * 0.25f;

        // Analogt de-aliasing & silk-filter (~13.5 kHz)
        float alpha = 1.0f - std::exp(-6.2831853f * 13500.0f / sr_);
        post_lp_ += alpha * (sig - post_lp_);

        out.filter_out = std::clamp(std::tanh(post_lp_ * 1.05f) * 0.88f, -1.0f, 1.0f);
        float vca_in = ctrl.ext_vca_in ? ext_vca_in : out.filter_out;
        out.main_out = std::clamp(dc_.Process(vca_in * out.env_out), -1.0f, 1.0f);
        return out;
    }

private:
    static inline float FastTanh(float x) {
        if (x > 2.8f) return 1.f;
        if (x < -2.8f) return -1.f;
        float x2 = x * x;
        return x * (27.f + x2) / (27.f + 9.f * x2);
    }
    static float CmosCreamy(float x, float bite) {
        float s = x * bite;
        float warm = s + 0.14f * s * std::abs(s) - 0.04f * s * s * s;
        return FastTanh(warm);
    }
    float sr_ = 48000.0f, env_ = 0.0f, s1_ = 0.0f, s2_ = 0.0f, post_lp_ = 0.0f, drift_ph_ = 0.17f;
    BandlimitedOsc osc1_, osc2_;
    DCBlocker dc_;
};

} // namespace swiss
