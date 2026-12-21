#pragma once
#include "SynthVoice.h"
#include "CalibrationData.h"
#include "filters/DCBlocker.h"
#include "voices/MoogVoice.h"
#include "voices/System100Voice.h"
#include "voices/SemVoice.h"
#include "voices/Prophet5Voice.h"
#include "voices/Arp2600Voice.h"
#include "voices/Ms20Voice.h"
#include "voices/WaspVoice.h"
#include "voices/Vcs3Voice.h"
#include "voices/Tb303Voice.h"
#include "voices/BuchlaVoice.h"
#include "voices/PpgVoice.h"
#include "voices/DxFmVoice.h"
#include <algorithm>
#include <cmath>

namespace swiss {
static inline float se_tanh(float x) {
    if (x > 3.0f) return 1.0f;
    if (x < -3.0f) return -1.0f;
    float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}


class SynthEngine {
public:
    static constexpr int kNumVoices = 12;

    void Init(float sample_rate) {
        sr_ = sample_rate > 1000.0f ? sample_rate : 48000.0f;
        dc_final_.Init(sr_);
        lfo_phase_ = 0.0f; sub_phase_ = 0.0f; silk_lp_ = 0.0f; drift_ph_ = 0.31f;
        cur_hz_ = 110.0f; adsr_val_ = 0.0f; adsr_stage_ = 0; prev_gate_ = false;
        fade_gain_ = 1.0f; target_idx_ = 0; active_idx_ = 0;

        voices_[0] = &v0_; voices_[1] = &v1_; voices_[2] = &v2_; voices_[3] = &v3_;
        voices_[4] = &v4_; voices_[5] = &v5_; voices_[6] = &v6_; voices_[7] = &v7_;
        voices_[8] = &v8_; voices_[9] = &v9_; voices_[10] = &v10_; voices_[11] = &v11_;
        for (int i = 0; i < kNumVoices; ++i) voices_[i]->Init(sr_);
    }

    void SetVoiceIndex(int idx) {
        target_idx_ = std::clamp(idx, 0, kNumVoices - 1);
    }
    int GetVoiceIndex() const { return active_idx_; }
    const char* GetActiveVoiceName() const { return voices_[active_idx_]->GetName(); }

    AudioFrame Process(const ControlState& ctrl, float ext_filt_in = 0.0f, float ext_vca_in = 0.0f) {
        // Mjuk 15 ms fade-out -> rensa filter -> fade-in vid rostbyte!
        float fade_step = 1.0f / (0.015f * sr_);
        if (active_idx_ != target_idx_) {
            fade_gain_ -= fade_step;
            if (fade_gain_ <= 0.0f) {
                fade_gain_ = 0.0f;
                active_idx_ = target_idx_;
                voices_[active_idx_]->Init(sr_); // Rensa filter i tystnad!
            }
        } else if (fade_gain_ < 1.0f) {
            fade_gain_ = std::min(1.0f, fade_gain_ + fade_step);
        }

        float lfo_hz = 0.1f * std::pow(250.0f, std::clamp(ctrl.lfo_rate, 0.0f, 1.0f));
        lfo_phase_ += lfo_hz / sr_;
        if (lfo_phase_ >= 1.0f) lfo_phase_ -= 1.0f;
        float lfo = std::sin(6.2831853f * lfo_phase_);

        float target_hz = std::clamp(ctrl.pitch_hz, 10.0f, sr_ * 0.45f);
        if (ctrl.glide <= 0.001f) cur_hz_ = target_hz;
        else cur_hz_ += (target_hz - cur_hz_) * (1.0f / (1.0f + ctrl.glide * 0.15f * sr_));
        drift_ph_ += 0.19f / sr_; if (drift_ph_ >= 1.0f) drift_ph_ -= 1.0f;
        float vco_drift = 1.0f + 0.0007f * std::sin(6.2831853f * drift_ph_);
        float pm = (lfo * ctrl.lfo_to_pitch * 0.1155245f); float mod_hz = cur_hz_ * vco_drift * (1.0f + pm + 0.5f * pm * pm);

        if ((ctrl.gate && !prev_gate_) || ctrl.ping_trig) adsr_stage_ = 1;
        if (!ctrl.gate && prev_gate_) adsr_stage_ = 3;
        prev_gate_ = ctrl.gate;

        if (adsr_stage_ == 1) {
            float atk = 0.002f + ctrl.env_attack * ctrl.env_attack * 2.0f;
            adsr_val_ += 1.0f / (atk * sr_);
            if (adsr_val_ >= 1.0f) { adsr_val_ = 1.0f; adsr_stage_ = 2; }
        } else if (adsr_stage_ == 2) {
            float dec = 0.01f + ctrl.env_decay * ctrl.env_decay * 2.5f;
            adsr_val_ += (ctrl.env_sustain - adsr_val_) * std::min(1.0f / (dec * sr_), 1.0f);
        } else if (adsr_stage_ == 3) {
            float rel = 0.005f + ctrl.env_release * ctrl.env_release * 1.6f;
            adsr_val_ -= adsr_val_ * std::min(1.0f / (rel * sr_), 1.0f);
            if (adsr_val_ < 0.0001f) { adsr_val_ = 0.0f; adsr_stage_ = 0; }
        }

        ControlState mod_c = ctrl;
        mod_c.pitch_hz = mod_hz;
        mod_c.cutoff = std::clamp(ctrl.cutoff + lfo * ctrl.lfo_to_cut * 0.45f, 0.0f, 1.0f);
        mod_c.gate = true;

        AudioFrame out = voices_[active_idx_]->Process(mod_c, ext_filt_in, ext_vca_in);

        sub_phase_ += (mod_hz * 0.5f) / sr_;
        if (sub_phase_ >= 1.0f) sub_phase_ -= 1.0f;
        float sub_sq = (sub_phase_ < 0.5f) ? 0.6f : -0.6f;

        float cal = kVoiceGainCalibration[active_idx_];
        float mixed = (out.filter_out * cal) * (1.0f - 0.35f * ctrl.sub_mix) + sub_sq * ctrl.sub_mix;
        float vca_src = ctrl.ext_vca_in ? ext_vca_in : mixed;

        out.env_out = adsr_val_;
        if (!std::isfinite(vca_src)) { vca_src = 0.0f; dc_final_.Init(sr_); silk_lp_ = 0.0f; }
        float raw = vca_src * adsr_val_ * ctrl.master_vol * fade_gain_ * 1.12f;
        float warm = raw + 0.08f * raw * std::abs(raw) - 0.03f * raw * raw * raw;
        float sat = se_tanh(warm) * 0.94f;
        float silk_a = 0.83f;
        silk_lp_ += silk_a * (sat - silk_lp_);
        out.main_out = dc_final_.Process(silk_lp_);
        return out;
    }

private:
    float sr_ = 48000.0f, lfo_phase_ = 0.0f, sub_phase_ = 0.0f, cur_hz_ = 110.0f, silk_lp_ = 0.0f, drift_ph_ = 0.31f;
    float adsr_val_ = 0.0f, fade_gain_ = 1.0f;
    int adsr_stage_ = 0, active_idx_ = 0, target_idx_ = 0;
    bool prev_gate_ = false;
    DCBlocker dc_final_;
    SynthVoice* voices_[kNumVoices] = {nullptr};
    MoogVoice v0_; System100Voice v1_; SemVoice v2_; Prophet5Voice v3_;
    Arp2600Voice v4_; Ms20Voice v5_; WaspVoice v6_; Vcs3Voice v7_;
    Tb303Voice v8_; BuchlaVoice v9_; PpgVoice v10_; DxFmVoice v11_;
};

} // namespace swiss
