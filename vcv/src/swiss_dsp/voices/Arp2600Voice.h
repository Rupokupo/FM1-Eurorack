#pragma once
#include <cstdint>
#include "../SynthVoice.h"
#include "../filters/DCBlocker.h"
#include "../filters/Oscillators.h"
#include "../filters/AnalogFilters.h"
#include <cmath>
#include <algorithm>
namespace swiss {
class Arp2600Voice : public SynthVoice {
public:
    void Init(float sample_rate) override {
        sr_ = sample_rate > 1000.0f ? sample_rate : 48000.0f;
        osc1_.Reset(); p2_ = 0.0f; sh_phase_ = 0.0f; sh_val_ = 0.0f; env_ = 0.0f; seed_ = 12345;
        ladder_.Reset(); dc_.Init(sr_);
    }
    const char* GetName() const override { return "05. ARP 2600"; }
    int GetId() const override { return 4; }
    AudioFrame Process(const ControlState& ctrl, float ext_filt_in, float ext_vca_in) override {
        AudioFrame out;
        float freq = std::clamp(ctrl.pitch_hz, 10.0f, sr_ * 0.45f);
        if (ctrl.octave_sub < 0) freq *= 0.5f;
        if (ctrl.octave_sub > 0) freq *= 2.0f;
        float osc1 = osc1_.NextSaw(freq, sr_);
        p2_ += (freq * (0.5f + ctrl.shape * 2.5f)) / sr_; if (p2_ >= 1.0f) p2_ -= 1.0f;
        float osc2 = std::sin(6.2831853f * p2_);
        out.vco_out = std::clamp(osc1 * (1.0f - ctrl.drive_fold) + (osc1 * osc2) * ctrl.drive_fold, -1.0f, 1.0f);

        sh_phase_ += (2.0f + ctrl.macro * 25.0f) / sr_;
        if (sh_phase_ >= 1.0f) {
            sh_phase_ -= 1.0f;
            seed_ = seed_ * 1664525u + 1013904223u;
            sh_val_ = ((seed_ >> 16) / 32768.0f) - 1.0f;
        }
        if (ctrl.ping_trig) env_ = 1.0f;
        float target = ctrl.gate ? 1.0f : 0.0f;
        float dec_sec = 0.01f + ctrl.env_decay * ctrl.env_decay * 2.2f;
        env_ += (target - env_) * std::min(ctrl.gate ? (1.0f/(0.003f*sr_)) : (1.0f/(dec_sec*sr_)), 1.0f);
        out.env_out = std::clamp(env_, 0.0f, 1.0f);

        float filt_in = ctrl.ext_filter_in ? ext_filt_in : out.vco_out;
        float mod_cut = std::clamp(ctrl.cutoff + env_ * ctrl.att1_cut * 0.6f + sh_val_ * ctrl.macro * 0.35f, 0.0f, 1.0f);
        float cut_hz = 25.0f * std::pow(450.0f, mod_cut);
        float sig = ladder_.Process(filt_in, cut_hz, sr_, ctrl.resonance, 1.15f, 4, 0.35f, 0.015f);
        out.filter_out = std::clamp(sig, -1.0f, 1.0f);
        float vca_in = ctrl.ext_vca_in ? ext_vca_in : out.filter_out;
        out.main_out = std::clamp(dc_.Process(vca_in * out.env_out), -1.0f, 1.0f);
        return out;
    }
private:
    float sr_ = 48000.0f, p2_ = 0.0f, sh_phase_ = 0.0f, sh_val_ = 0.0f, env_ = 0.0f;
    uint32_t seed_ = 12345;
    BandlimitedOsc osc1_; TptLadderFilter ladder_; DCBlocker dc_;
};
}
