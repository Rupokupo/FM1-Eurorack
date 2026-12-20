#pragma once
#include "../SynthVoice.h"
#include "../filters/DCBlocker.h"
#include "../filters/Oscillators.h"
#include "../filters/AnalogFilters.h"
#include <cmath>
#include <algorithm>
namespace swiss {
class Ms20Voice : public SynthVoice {
public:
    void Init(float sample_rate) override {
        sr_ = sample_rate > 1000.0f ? sample_rate : 48000.0f;
        osc_.Reset(); ms20_.Reset(); dc_.Init(sr_); env_ = 0.0f;
    }
    const char* GetName() const override { return "06. KORG MS-20"; }
    int GetId() const override { return 5; }
    AudioFrame Process(const ControlState& ctrl, float ext_filt_in, float ext_vca_in) override {
        AudioFrame out;
        float freq = std::clamp(ctrl.pitch_hz, 10.0f, sr_ * 0.45f);
        if (ctrl.octave_sub < 0) freq *= 0.5f;
        if (ctrl.octave_sub > 0) freq *= 2.0f;
        float saw = osc_.NextSaw(freq, sr_);
        float sqr = osc_.PulseFromCurrentPhase(freq / sr_, 0.5f);
        out.vco_out = std::clamp(saw * (1.0f - ctrl.shape) + sqr * ctrl.shape, -1.0f, 1.0f);

        if (ctrl.ping_trig) env_ = 1.0f;
        float target = ctrl.gate ? 1.0f : 0.0f;
        float dec_sec = 0.01f + ctrl.env_decay * ctrl.env_decay * 2.0f;
        env_ += (target - env_) * std::min(ctrl.gate ? (1.0f/(0.003f*sr_)) : (1.0f/(dec_sec*sr_)), 1.0f);
        out.env_out = std::clamp(env_, 0.0f, 1.0f);

        float filt_in = ctrl.ext_filter_in ? ext_filt_in : out.vco_out;
        float hp_hz = 25.0f * std::pow(80.0f, ctrl.macro);
        float mod_cut = std::clamp(ctrl.cutoff + env_ * ctrl.att1_cut * 0.65f, 0.0f, 1.0f);
        float lp_hz = 25.0f * std::pow(450.0f, mod_cut);
        float sig = ms20_.Process(filt_in, lp_hz, hp_hz, sr_, ctrl.resonance, 1.3f + ctrl.drive_fold * 4.5f);
        out.filter_out = std::clamp(sig * 0.85f, -1.0f, 1.0f);
        float vca_in = ctrl.ext_vca_in ? ext_vca_in : out.filter_out;
        out.main_out = std::clamp(dc_.Process(vca_in * out.env_out), -1.0f, 1.0f);
        return out;
    }
private:
    float sr_ = 48000.0f, env_ = 0.0f;
    BandlimitedOsc osc_; TptMs20Filter ms20_; DCBlocker dc_;
};
}
