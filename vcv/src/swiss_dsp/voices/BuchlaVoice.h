#pragma once
#include "../SynthVoice.h"
#include "../filters/DCBlocker.h"
#include <cmath>
#include <algorithm>
namespace swiss {
class BuchlaVoice : public SynthVoice {
public:
    void Init(float sample_rate) override {
        sr_ = sample_rate > 1000.0f ? sample_rate : 48000.0f;
        phase_ = 0.0f; vactrol_ = 0.0f; lp1_ = 0.0f; lp2_ = 0.0f; dc_.Init(sr_);
    }
    const char* GetName() const override { return "10. BUCHLA WEST"; }
    int GetId() const override { return 9; }
    AudioFrame Process(const ControlState& ctrl, float ext_filt_in, float ext_vca_in) override {
        AudioFrame out;
        float freq = std::clamp(ctrl.pitch_hz, 10.0f, sr_ * 0.45f);
        if (ctrl.octave_sub < 0) freq *= 0.5f;
        if (ctrl.octave_sub > 0) freq *= 2.0f;
        phase_ += freq / sr_; if (phase_ >= 1.0f) phase_ -= 1.0f;

        // West Coast komplex oscillator: Sinus -> Wavefolder (Drive/Fold + Shape)
        float sine = std::sin(6.2831853f * phase_);
        float fold_gain = 1.0f + ctrl.drive_fold * 6.5f;
        float sym = (ctrl.shape - 0.5f) * 0.6f;
        float folded = std::sin((sine + sym) * fold_gain * 1.5707963f);
        out.vco_out = std::clamp(folded, -1.0f, 1.0f);

        // Vactrol Low Pass Gate (LPG) med trog organisk avklingning + Ping/Strike
        if (ctrl.ping_trig) vactrol_ = 1.0f;
        float target = ctrl.gate ? 1.0f : 0.0f;
        float dec_sec = 0.04f + ctrl.env_decay * ctrl.env_decay * 2.2f;
        float rate = ctrl.gate ? (1.0f / (0.006f * sr_)) : (1.0f / (dec_sec * sr_));
        vactrol_ += (target - vactrol_) * std::min(rate, 1.0f);
        out.env_out = std::clamp(vactrol_, 0.0f, 1.0f);

        float filt_in = ctrl.ext_filter_in ? ext_filt_in : out.vco_out;
        // LPG styr bade frekvens och amplitud samtidigt
        float lpg_open = std::clamp(ctrl.cutoff * 0.4f + vactrol_ * (0.4f + ctrl.att1_cut * 0.6f), 0.0f, 1.0f);
        float cut_hz = std::clamp(40.0f * std::pow(450.0f, lpg_open), 40.0f, sr_ * 0.42f);
        float f = std::min(0.85f, 2.0f * std::sin(3.14159265f * cut_hz / sr_)); if (!std::isfinite(lp1_)) lp1_ = lp2_ = 0.0f;
        float res = std::clamp(ctrl.resonance, 0.0f, 0.85f) * 1.5f;
        for (int os = 0; os < 2; ++os) {
            float x = filt_in - res * lp2_;
            lp1_ += f * (x - lp1_);
            lp2_ += f * (lp1_ - lp2_);
        }
        out.filter_out = std::clamp(lp2_, -1.0f, 1.0f);
        float vca_in = ctrl.ext_vca_in ? ext_vca_in : out.filter_out;
        float vca_gain = std::pow(out.env_out, 1.3f);
        out.main_out = std::clamp(dc_.Process(vca_in), -1.0f, 1.0f);
        return out;
    }
private:
    float sr_ = 48000.0f, phase_ = 0.0f, vactrol_ = 0.0f, lp1_ = 0.0f, lp2_ = 0.0f;
    DCBlocker dc_;
};
}
