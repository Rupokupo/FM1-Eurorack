#pragma once
#include "../SynthVoice.h"
#include "../filters/DCBlocker.h"
#include "../filters/AnalogFilters.h"
#include <cmath>
#include <algorithm>
namespace swiss {
class PpgVoice : public SynthVoice {
public:
    void Init(float sample_rate) override {
        sr_ = sample_rate > 1000.0f ? sample_rate : 48000.0f;
        phase_ = 0.0f; env_ = 0.0f; ladder_.Reset(); dc_.Init(sr_);
    }
    const char* GetName() const override { return "11. PPG WAVE"; }
    int GetId() const override { return 10; }
    AudioFrame Process(const ControlState& ctrl, float ext_filt_in, float ext_vca_in) override {
        AudioFrame out;
        float freq = std::clamp(ctrl.pitch_hz, 10.0f, sr_ * 0.45f);
        if (ctrl.octave_sub < 0) freq *= 0.5f;
        if (ctrl.octave_sub > 0) freq *= 2.0f;
        phase_ += freq / sr_; if (phase_ >= 1.0f) phase_ -= 1.0f;

        if (ctrl.ping_trig) env_ = 1.0f;
        float target = ctrl.gate ? 1.0f : 0.0f;
        float dec_sec = 0.015f + ctrl.env_decay * ctrl.env_decay * 2.5f;
        env_ += (target - env_) * std::min(ctrl.gate ? (1.0f/(0.005f*sr_)) : (1.0f/(dec_sec*sr_)), 1.0f);
        out.env_out = std::clamp(env_, 0.0f, 1.0f);

        float wt = std::clamp(ctrl.shape + env_ * ctrl.macro * 0.5f, 0.0f, 1.0f);
        float p = phase_ * 6.2831853f;
        float w0 = std::sin(p);
        float w1 = std::sin(p) + 0.5f * std::sin(2.0f * p) + 0.33f * std::sin(3.0f * p);
        float w2 = std::sin(p) + 0.4f * std::sin(5.0f * p) + 0.3f * std::sin(7.0f * p);
        float w3 = std::sin(p + 2.5f * std::sin(4.0f * p));
        float osc = (wt < 0.33f) ? (w0 * (1.0f - wt*3.0f) + w1 * (wt*3.0f))
                  : (wt < 0.66f) ? (w1 * (1.0f - (wt-0.33f)*3.0f) + w2 * ((wt-0.33f)*3.0f))
                                 : (w2 * (1.0f - (wt-0.66f)*3.0f) + w3 * ((wt-0.66f)*3.0f));
        if (ctrl.drive_fold > 0.05f) {
            float steps = 64.0f - ctrl.drive_fold * 48.0f;
            osc = std::round(osc * steps) / steps;
        }
        out.vco_out = std::clamp(osc * 0.7f, -1.0f, 1.0f);

        float filt_in = ctrl.ext_filter_in ? ext_filt_in : out.vco_out;
        float mod_cut = std::clamp(ctrl.cutoff + env_ * ctrl.att1_cut * 0.6f, 0.0f, 1.0f);
        float cut_hz = 25.0f * std::pow(450.0f, mod_cut);
        float sig = ladder_.Process(filt_in, cut_hz, sr_, ctrl.resonance, 1.1f + ctrl.drive_fold * 2.0f, 4, 0.35f, 0.01f);
        out.filter_out = std::clamp(sig, -1.0f, 1.0f);
        float vca_in = ctrl.ext_vca_in ? ext_vca_in : out.filter_out;
        out.main_out = std::clamp(dc_.Process(vca_in * out.env_out), -1.0f, 1.0f);
        return out;
    }
private:
    float sr_ = 48000.0f, phase_ = 0.0f, env_ = 0.0f;
    TptLadderFilter ladder_; DCBlocker dc_;
};
}
