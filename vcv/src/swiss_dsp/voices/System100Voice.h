#pragma once
#include "../SynthVoice.h"
#include "../filters/DCBlocker.h"
#include "../filters/Oscillators.h"
#include "../filters/AnalogFilters.h"
#include <cmath>
#include <algorithm>
namespace swiss {
class System100Voice : public SynthVoice {
public:
    void Init(float sample_rate) override {
        sr_ = sample_rate > 1000.0f ? sample_rate : 48000.0f;
        osc_.Reset(); sub_.Reset(); hp_.Reset(); ladder_.Reset(); dc_.Init(sr_); env_ = 0.0f;
    }
    const char* GetName() const override { return "02. SYSTEM 100"; }
    int GetId() const override { return 1; }
    AudioFrame Process(const ControlState& ctrl, float ext_filt_in, float ext_vca_in) override {
        AudioFrame out;
        float freq = std::clamp(ctrl.pitch_hz, 10.0f, sr_ * 0.45f);
        if (ctrl.octave_sub < 0) freq *= 0.5f;
        if (ctrl.octave_sub > 0) freq *= 2.0f;
        float saw = osc_.NextSaw(freq, sr_);
        float pulse = osc_.PulseFromCurrentPhase(freq / sr_, 0.1f + ctrl.shape * 0.8f);
        sub_.NextSaw(freq * 0.5f, sr_);
        float sub = sub_.PulseFromCurrentPhase((freq * 0.5f) / sr_, 0.5f);
        out.vco_out = std::clamp((saw * 0.5f + pulse * 0.5f) * (1.0f - 0.4f * ctrl.macro) + sub * (0.4f * ctrl.macro), -1.0f, 1.0f);

        if (ctrl.ping_trig) env_ = 1.0f;
        float target = ctrl.gate ? 1.0f : 0.0f;
        float dec_sec = 0.008f + ctrl.env_decay * ctrl.env_decay * 2.0f;
        env_ += (target - env_) * std::min(ctrl.gate ? (1.0f/(0.002f*sr_)) : (1.0f/(dec_sec*sr_)), 1.0f);
        out.env_out = std::clamp(env_, 0.0f, 1.0f);

        float filt_in = ctrl.ext_filter_in ? ext_filt_in : out.vco_out;
        float g_hp = std::tan(3.14159265f * (25.0f + ctrl.drive_fold * 650.0f) / sr_);
        float sig = hp_.ProcessHP(filt_in, g_hp);
        float mod_cut = std::clamp(ctrl.cutoff + env_ * ctrl.att1_cut * 0.65f, 0.0f, 1.0f);
        float cut_hz = 25.0f * std::pow(450.0f, mod_cut);
        out.filter_out = std::clamp(ladder_.Process(sig, cut_hz, sr_, ctrl.resonance, 1.25f, 4, 0.4f, 0.012f), -1.0f, 1.0f);
        float vca_in = ctrl.ext_vca_in ? ext_vca_in : out.filter_out;
        out.main_out = std::clamp(dc_.Process(vca_in * out.env_out), -1.0f, 1.0f);
        return out;
    }
private:
    float sr_ = 48000.0f, env_ = 0.0f;
    BandlimitedOsc osc_, sub_; TptOnePole hp_; TptLadderFilter ladder_; DCBlocker dc_;
};
}
