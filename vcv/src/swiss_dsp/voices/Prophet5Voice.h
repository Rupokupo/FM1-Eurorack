#pragma once
#include "../SynthVoice.h"
#include "../filters/DCBlocker.h"
#include "../filters/Oscillators.h"
#include "../filters/AnalogFilters.h"
#include <cmath>
#include <algorithm>
namespace swiss {
class Prophet5Voice : public SynthVoice {
public:
    void Init(float sample_rate) override {
        sr_ = sample_rate > 1000.0f ? sample_rate : 48000.0f;
        osc1_.Reset(); osc2_.Reset(); ladder_.Reset(); dc_.Init(sr_); env_ = 0.0f;
    }
    const char* GetName() const override { return "04. PROPHET-5"; }
    int GetId() const override { return 3; }
    AudioFrame Process(const ControlState& ctrl, float ext_filt_in, float ext_vca_in) override {
        AudioFrame out;
        if (ctrl.ping_trig) env_ = 1.0f;
        float target = ctrl.gate ? 1.0f : 0.0f;
        float dec_sec = 0.015f + ctrl.env_decay * ctrl.env_decay * 2.5f;
        env_ += (target - env_) * std::min(ctrl.gate ? (1.0f/(0.004f*sr_)) : (1.0f/(dec_sec*sr_)), 1.0f);
        out.env_out = std::clamp(env_, 0.0f, 1.0f);

        float base_f = std::clamp(ctrl.pitch_hz, 10.0f, sr_ * 0.45f);
        if (ctrl.octave_sub < 0) base_f *= 0.5f;
        if (ctrl.octave_sub > 0) base_f *= 2.0f;

        // Osc B + Poly-Mod FM pa Osc A
        float f2 = base_f * (0.5f + ctrl.shape * 1.5f);
        osc2_.NextSaw(f2, sr_);
        float osc_b = osc2_.TriangleFromCurrentPhase(f2 / sr_);
        float f1 = std::clamp(base_f + osc_b * base_f * ctrl.macro * 0.65f, 10.0f, sr_ * 0.42f);
        float osc_a = osc1_.NextSaw(f1, sr_);
        out.vco_out = std::clamp(osc_a * 0.65f + osc_b * 0.35f, -1.0f, 1.0f);

        float filt_in = ctrl.ext_filter_in ? ext_filt_in : out.vco_out;
        float poly_f = osc_b * ctrl.macro * 0.22f;
        float mod_cut = std::clamp(ctrl.cutoff + env_ * ctrl.att1_cut * 0.6f + poly_f, 0.0f, 1.0f);
        float cut_hz = 25.0f * std::pow(450.0f, mod_cut);
        float sig = ladder_.Process(filt_in, cut_hz, sr_, ctrl.resonance, 1.15f + ctrl.drive_fold * 2.5f, 4, 0.35f, 0.014f);
        out.filter_out = std::clamp(sig, -1.0f, 1.0f);
        float vca_in = ctrl.ext_vca_in ? ext_vca_in : out.filter_out;
        out.main_out = std::clamp(dc_.Process(vca_in * out.env_out), -1.0f, 1.0f);
        return out;
    }
private:
    float sr_ = 48000.0f, env_ = 0.0f;
    BandlimitedOsc osc1_, osc2_; TptLadderFilter ladder_; DCBlocker dc_;
};
}
