#pragma once
#include "../SynthVoice.h"
#include "../filters/DCBlocker.h"
#include "../filters/Oscillators.h"
#include <cmath>
#include <algorithm>
namespace swiss {
class SemVoice : public SynthVoice {
public:
    void Init(float sample_rate) override {
        sr_ = sample_rate > 1000.0f ? sample_rate : 48000.0f;
        osc_.Reset(); env_ = 0.0f; ic1eq_ = 0.0f; ic2eq_ = 0.0f; dc_.Init(sr_);
    }
    const char* GetName() const override { return "03. OBERHEIM SEM"; }
    int GetId() const override { return 2; }
    AudioFrame Process(const ControlState& ctrl, float ext_filt_in, float ext_vca_in) override {
        AudioFrame out;
        float freq = std::clamp(ctrl.pitch_hz, 10.0f, sr_ * 0.45f);
        if (ctrl.octave_sub < 0) freq *= 0.5f;
        if (ctrl.octave_sub > 0) freq *= 2.0f;
        float saw = osc_.NextSaw(freq, sr_);
        float tri = osc_.TriangleFromCurrentPhase(freq / sr_);
        out.vco_out = std::clamp(saw * (1.0f - ctrl.shape) + tri * ctrl.shape, -1.0f, 1.0f);

        if (ctrl.ping_trig) env_ = 1.0f;
        float target = ctrl.gate ? 1.0f : 0.0f;
        float dec_sec = 0.015f + ctrl.env_decay * ctrl.env_decay * 2.5f;
        env_ += (target - env_) * std::min(ctrl.gate ? (1.0f/(0.005f*sr_)) : (1.0f/(dec_sec*sr_)), 1.0f);
        out.env_out = std::clamp(env_, 0.0f, 1.0f);

        float filt_in = ctrl.ext_filter_in ? ext_filt_in : out.vco_out;
        float mod_cut = std::clamp(ctrl.cutoff + env_ * ctrl.att1_cut * 0.6f, 0.0f, 1.0f);
        float cut_hz = std::clamp(25.0f * std::pow(450.0f, mod_cut), 25.0f, sr_ * 0.42f);

        float g = std::tan(3.14159265f * cut_hz / sr_);
        float k = 2.0f - 1.85f * std::clamp(ctrl.resonance, 0.0f, 0.96f);
        float a1 = 1.0f / (1.0f + g * (g + k));
        float a2 = g * a1; float a3 = g * a2;
        float v3 = filt_in - ic2eq_;
        float v1 = a1 * ic1eq_ + a2 * v3;
        float v2 = ic2eq_ + a2 * ic1eq_ + a3 * v3;
        ic1eq_ = 2.0f * v1 - ic1eq_;
        ic2eq_ = 2.0f * v2 - ic2eq_;

        float lp = v2, bp = v1 * 1.4f, hp = filt_in - k * v1 - v2;
        // Mode: 0=LP->Notch morph via Macro, 1=BP, 2=HP
        float notch = lp + hp;
        float lp_morph = lp * (1.0f - ctrl.macro) + notch * ctrl.macro;
        float sig = (ctrl.mode_type == 1) ? bp : (ctrl.mode_type == 2 ? hp : lp_morph);

        out.filter_out = std::clamp(sig * 0.9f, -1.0f, 1.0f);
        float vca_in = ctrl.ext_vca_in ? ext_vca_in : out.filter_out;
        out.main_out = std::clamp(dc_.Process(vca_in * out.env_out), -1.0f, 1.0f);
        return out;
    }
private:
    float sr_ = 48000.0f, env_ = 0.0f, ic1eq_ = 0.0f, ic2eq_ = 0.0f;
    BandlimitedOsc osc_; DCBlocker dc_;
};
}
