#pragma once
#include "../SynthVoice.h"
#include "../filters/DCBlocker.h"
#include <cmath>
#include <algorithm>
namespace swiss {
class DxFmVoice : public SynthVoice {
public:
    void Init(float sample_rate) override {
        sr_ = sample_rate > 1000.0f ? sample_rate : 48000.0f;
        cp_ = 0.0f; mp_ = 0.0f; env_ = 0.0f; lp1_ = 0.0f; lp2_ = 0.0f; dc_.Init(sr_);
    }
    const char* GetName() const override { return "12. DX FM-VOICE"; }
    int GetId() const override { return 11; }
    AudioFrame Process(const ControlState& ctrl, float ext_filt_in, float ext_vca_in) override {
        AudioFrame out;
        float freq = std::clamp(ctrl.pitch_hz, 10.0f, sr_ * 0.45f);
        if (ctrl.octave_sub < 0) freq *= 0.5f;
        if (ctrl.octave_sub > 0) freq *= 2.0f;

        if (ctrl.ping_trig) env_ = 1.0f;
        float target = ctrl.gate ? 1.0f : 0.0f;
        float dec_sec = 0.015f + ctrl.env_decay * ctrl.env_decay * 2.5f;
        env_ += (target - env_) * std::min(ctrl.gate ? (1.0f/(0.002f*sr_)) : (1.0f/(dec_sec*sr_)), 1.0f);
        out.env_out = std::clamp(env_, 0.0f, 1.0f);

        // 2-Op DX FM: Shape valjer harmonisk Ratio (0.5, 1, 2, 3, 4, 7, 14)
        static const float ratios[7] = {0.5f, 1.0f, 2.0f, 3.0f, 4.0f, 7.0f, 14.0f};
        int r_idx = std::min(6, (int)(ctrl.shape * 6.99f));
        float mod_freq = freq * ratios[r_idx];
        mp_ += mod_freq / sr_; if (mp_ >= 1.0f) mp_ -= 1.0f;
        cp_ += freq / sr_; if (cp_ >= 1.0f) cp_ -= 1.0f;

        float mod_sig = std::sin(6.2831853f * mp_);
        // Feedback via Macro + FM Index via Drive/Fold och Envelope
        float fb = std::sin(6.2831853f * mp_) * ctrl.macro * 1.2f;
        float index = (ctrl.drive_fold * 5.0f) * (0.3f + 0.7f * env_);
        float carrier = std::sin(6.2831853f * cp_ + index * (mod_sig + fb));
        out.vco_out = std::clamp(carrier, -1.0f, 1.0f);

        float filt_in = ctrl.ext_filter_in ? ext_filt_in : out.vco_out;
        float mod_cut = std::clamp(ctrl.cutoff + env_ * ctrl.att1_cut * 0.5f, 0.0f, 1.0f);
        float cut_hz = std::clamp(40.0f * std::pow(500.0f, mod_cut), 40.0f, sr_ * 0.44f);
        float f = std::min(0.85f, 2.0f * std::sin(3.14159265f * cut_hz / sr_)); if (!std::isfinite(lp1_)) lp1_ = lp2_ = 0.0f;
        float res = std::clamp(ctrl.resonance, 0.0f, 0.9f) * 1.5f;
        for (int os = 0; os < 2; ++os) {
            float x = filt_in - res * lp2_;
            lp1_ += f * (x - lp1_);
            lp2_ += f * (lp1_ - lp2_);
        }
        out.filter_out = std::clamp(lp2_, -1.0f, 1.0f);
        float vca_in = ctrl.ext_vca_in ? ext_vca_in : out.filter_out;
        out.main_out = std::clamp(dc_.Process(vca_in), -1.0f, 1.0f);
        return out;
    }
private:
    float sr_ = 48000.0f, cp_ = 0.0f, mp_ = 0.0f, env_ = 0.0f, lp1_ = 0.0f, lp2_ = 0.0f;
    DCBlocker dc_;
};
}
