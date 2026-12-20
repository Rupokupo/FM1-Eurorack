#pragma once
#include "../SynthVoice.h"
#include "../filters/DCBlocker.h"
#include <cmath>
#include <algorithm>
namespace swiss {
class MoogVoice : public SynthVoice {
public:
    void Init(float sample_rate) override {
        sr_ = sample_rate > 1000.0f ? sample_rate : 48000.0f;
        phase_ = 0.0f; sub_phase_ = 0.0f; env_ = 0.0f;
        for (int i = 0; i < 4; ++i) stage_[i] = 0.0f;
        dc_.Init(sr_);
    }
    const char* GetName() const override { return "01. MOOG LADDER"; }
    int GetId() const override { return 0; }
    AudioFrame Process(const ControlState& ctrl, float ext_filt_in, float ext_vca_in) override {
        AudioFrame out;
        float freq = std::clamp(ctrl.pitch_hz, 10.0f, sr_ * 0.45f);
        if (ctrl.octave_sub < 0) freq *= 0.5f;
        if (ctrl.octave_sub > 0) freq *= 2.0f;
        float dt = freq / sr_;
        phase_ += dt; if (phase_ >= 1.0f) phase_ -= 1.0f;
        sub_phase_ += dt * 0.5f; if (sub_phase_ >= 1.0f) sub_phase_ -= 1.0f;
        float saw = (2.0f * phase_ - 1.0f) - PolyBlep(phase_, dt);
        float sub = (sub_phase_ < 0.5f) ? 1.0f : -1.0f;
        out.vco_out = std::clamp(saw * (1.0f - 0.5f * ctrl.macro) + sub * (0.5f * ctrl.macro), -1.0f, 1.0f);
        if (ctrl.ping_trig) env_ = 1.0f;
        float target = ctrl.gate ? 1.0f : 0.0f;
        float dec_sec = 0.01f + ctrl.env_decay * ctrl.env_decay * 2.5f;
        float coeff = ctrl.gate ? (1.0f / (0.004f * sr_)) : (1.0f / (dec_sec * sr_));
        env_ += (target - env_) * std::min(coeff, 1.0f);
        out.env_out = std::clamp(env_, 0.0f, 1.0f);
        float filt_in = ctrl.ext_filter_in ? ext_filt_in : out.vco_out;
        float drive = 1.0f + ctrl.drive_fold * 4.0f;
        float mod_cut = std::clamp(ctrl.cutoff + env_ * ctrl.att1_cut * 0.6f, 0.0f, 1.0f);
        float cut_hz = std::clamp(20.0f * std::pow(1000.0f, mod_cut), 20.0f, sr_ * 0.42f);
        float f = 2.0f * std::sin(3.14159265f * cut_hz / sr_);
        float res = std::clamp(ctrl.resonance, 0.0f, 0.98f) * 3.95f;
        float lp = 0.0f;
        for (int os = 0; os < 2; ++os) {
            float fb = res * (stage_[3] - 0.5f * filt_in);
            float x = std::tanh((filt_in - fb) * drive);
            stage_[0] += (f * 0.5f) * (x - stage_[0]);
            stage_[1] += (f * 0.5f) * (stage_[0] - stage_[1]);
            stage_[2] += (f * 0.5f) * (stage_[1] - stage_[2]);
            stage_[3] += (f * 0.5f) * (stage_[2] - stage_[3]);
            lp = stage_[3];
        }
        out.filter_out = std::clamp(lp * 0.9f, -1.0f, 1.0f);
        float vca_in = ctrl.ext_vca_in ? ext_vca_in : out.filter_out;
        out.main_out = std::clamp(dc_.Process(vca_in * out.env_out), -1.0f, 1.0f);
        return out;
    }
private:
    float PolyBlep(float t, float dt) {
        if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
        if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
        return 0.0f;
    }
    float sr_ = 48000.0f, phase_ = 0.0f, sub_phase_ = 0.0f, env_ = 0.0f, stage_[4] = {0.0f};
    DCBlocker dc_;
};
}
