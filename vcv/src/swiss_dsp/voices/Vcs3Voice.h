#pragma once
#include "../SynthVoice.h"
#include "../filters/DCBlocker.h"
#include "../filters/Oscillators.h"
#include "../filters/AnalogFilters.h"
#include <cmath>
#include <algorithm>
namespace swiss {
class Vcs3Voice : public SynthVoice {
public:
    void Init(float sample_rate) override {
        sr_ = sample_rate > 1000.0f ? sample_rate : 48000.0f;
        osc_.Reset(); ladder_.Reset(); dc_.Init(sr_); env_ = 0.0f;
    }
    const char* GetName() const override { return "08. EMS VCS3"; }
    int GetId() const override { return 7; }
    AudioFrame Process(const ControlState& ctrl, float ext_filt_in, float ext_vca_in) override {
        AudioFrame out;
        float freq = std::clamp(ctrl.pitch_hz, 10.0f, sr_ * 0.45f);
        if (ctrl.octave_sub < 0) freq *= 0.5f;
        if (ctrl.octave_sub > 0) freq *= 2.0f;

        float saw = osc_.NextSaw(freq, sr_);
        float tri = osc_.TriangleFromCurrentPhase(freq / sr_);
        out.vco_out = std::clamp(tri * (1.0f - ctrl.shape) + saw * ctrl.shape, -1.0f, 1.0f);

        if (ctrl.ping_trig) env_ = 1.0f;
        float target = ctrl.gate ? 1.0f : 0.0f;
        float dec_sec = 0.02f + ctrl.env_decay * ctrl.env_decay * 2.5f;
        env_ += (target - env_) * std::min(ctrl.gate ? (1.0f/(0.008f*sr_)) : (1.0f/(dec_sec*sr_)), 1.0f);
        out.env_out = std::clamp(env_, 0.0f, 1.0f);

        float filt_in = ctrl.ext_filter_in ? ext_filt_in : out.vco_out;
        float mod_cut = std::clamp(ctrl.cutoff + env_ * ctrl.att1_cut * 0.55f, 0.0f, 1.0f);
        float cut_hz = 25.0f * std::pow(420.0f, mod_cut);

        // 100% stabilt 3-poligt (18 dB/okt) ZDF Diode Ladder med komponenttolerans
        float drive = 1.15f + ctrl.drive_fold * 3.0f;
        float tol = 0.015f + ctrl.macro * 0.03f;
        float sig = ladder_.Process(filt_in, cut_hz, sr_, ctrl.resonance, drive, 3, 0.45f, tol);

        out.filter_out = std::clamp(sig, -1.0f, 1.0f);
        float vca_in = ctrl.ext_vca_in ? ext_vca_in : out.filter_out;
        out.main_out = std::clamp(dc_.Process(vca_in * out.env_out), -1.0f, 1.0f);
        return out;
    }
private:
    float sr_ = 48000.0f, env_ = 0.0f;
    BandlimitedOsc osc_; TptLadderFilter ladder_; DCBlocker dc_;
};
}
