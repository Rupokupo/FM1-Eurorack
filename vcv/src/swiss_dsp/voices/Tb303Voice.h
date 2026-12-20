#pragma once
#include "../SynthVoice.h"
#include "../filters/DCBlocker.h"
#include "../filters/Oscillators.h"
#include "../filters/AnalogFilters.h"
#include <cmath>
#include <algorithm>
namespace swiss {
class Tb303Voice : public SynthVoice {
public:
    void Init(float sample_rate) override {
        sr_ = sample_rate > 1000.0f ? sample_rate : 48000.0f;
        osc_.Reset(); cur_hz_ = 110.0f; env_ = 0.0f; acc_env_ = 0.0f;
        ladder_.Reset(); dc_.Init(sr_);
    }
    const char* GetName() const override { return "09. TB-303 ACID"; }
    int GetId() const override { return 8; }
    AudioFrame Process(const ControlState& ctrl, float ext_filt_in, float ext_vca_in) override {
        AudioFrame out;
        float target_hz = std::clamp(ctrl.pitch_hz, 10.0f, sr_ * 0.45f);
        if (ctrl.octave_sub < 0) target_hz *= 0.5f;
        if (ctrl.octave_sub > 0) target_hz *= 2.0f;
        cur_hz_ += (target_hz - cur_hz_) * (1.0f / (1.0f + ctrl.macro * 0.08f * sr_));

        float saw = osc_.NextSaw(cur_hz_, sr_);
        float sqr = osc_.PulseFromCurrentPhase(cur_hz_ / sr_, 0.5f) * 0.85f;
        out.vco_out = std::clamp(saw * (1.0f - ctrl.shape) + sqr * ctrl.shape, -1.0f, 1.0f);

        if (ctrl.ping_trig) { env_ = 1.0f; acc_env_ = 1.0f; }
        float target = ctrl.gate ? 1.0f : 0.0f;
        float dec_sec = 0.012f + ctrl.env_decay * ctrl.env_decay * 1.2f;
        env_ += (target - env_) * std::min(ctrl.gate ? (1.0f/(0.002f*sr_)) : (1.0f/(dec_sec*sr_)), 1.0f);
        acc_env_ *= std::exp(-1.0f / (0.12f * sr_));
        out.env_out = std::clamp(env_, 0.0f, 1.0f);

        float filt_in = ctrl.ext_filter_in ? ext_filt_in : out.vco_out;
        float mod_cut = std::clamp(ctrl.cutoff + env_ * ctrl.att1_cut * 0.65f + acc_env_ * 0.28f, 0.0f, 1.0f);
        float cut_hz = 30.0f * std::pow(320.0f, mod_cut);
        float res = std::clamp(ctrl.resonance + acc_env_ * 0.12f, 0.0f, 0.97f);
        float sig = ladder_.Process(filt_in, cut_hz, sr_, res, 1.25f + ctrl.drive_fold * 3.4f, 4, 0.35f, 0.02f);
        out.filter_out = std::clamp(sig, -1.0f, 1.0f);
        float vca_in = ctrl.ext_vca_in ? ext_vca_in : out.filter_out;
        out.main_out = std::clamp(dc_.Process(vca_in * out.env_out * (1.0f + acc_env_ * 0.35f)), -1.0f, 1.0f);
        return out;
    }
private:
    float sr_ = 48000.0f, cur_hz_ = 110.0f, env_ = 0.0f, acc_env_ = 0.0f;
    BandlimitedOsc osc_; TptLadderFilter ladder_; DCBlocker dc_;
};
}
