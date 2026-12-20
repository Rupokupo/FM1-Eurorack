#pragma once
#include <vector>
#include <cmath>
#include <algorithm>

namespace swiss {

class StereoBbdAndDelay {
public:
    void Init(float sample_rate) {
        sr_ = sample_rate > 1000.0f ? sample_rate : 48000.0f;
        chorus_buf_.assign((size_t)(sr_ * 0.05f), 0.0f);
        delay_l_.assign((size_t)(sr_ * 1.5f), 0.0f);
        delay_r_.assign((size_t)(sr_ * 1.5f), 0.0f);
        c_write_ = 0; d_write_ = 0; lfo_ = 0.0f; lp_l_ = 0.0f; lp_r_ = 0.0f;
    }

    void Process(float in_mono, float chorus_amt, float dly_time_norm,
                 float dly_fb, float dly_mix, float& out_l, float& out_r) {
        // 1. Analog BBD Stereo Chorus (2 modulerade linjer i motfas)
        chorus_buf_[c_write_] = in_mono;
        lfo_ += 0.65f / sr_;
        if (lfo_ >= 1.0f) lfo_ -= 1.0f;
        float mod = std::sin(6.2831853f * lfo_);

        float base_s = 0.007f * sr_;
        float depth_s = 0.0032f * sr_;
        float c_l = ReadInterp(chorus_buf_, c_write_, base_s + mod * depth_s);
        float c_r = ReadInterp(chorus_buf_, c_write_, base_s - mod * depth_s);
        c_write_ = (c_write_ + 1) % chorus_buf_.size();

        float wet_c = std::clamp(chorus_amt, 0.0f, 1.0f) * 0.65f;
        float sig_l = in_mono + c_l * wet_c;
        float sig_r = in_mono + c_r * wet_c;

        // 2. Stereo Ping-Pong / Tape BBD Delay (med varmt LP-filter i loopen)
        float d_sec = 0.06f + std::clamp(dly_time_norm, 0.0f, 1.0f) * 0.74f;
        float d_samp_l = d_sec * sr_;
        float d_samp_r = d_sec * 0.75f * sr_; // Punkterad rytm i hoger kanal!

        float tap_l = ReadInterp(delay_l_, d_write_, d_samp_l);
        float tap_r = ReadInterp(delay_r_, d_write_, d_samp_r);

        // Varmt analogt LP-filter (~3.5 kHz) i feedback-loopen
        float alpha = 0.32f;
        lp_l_ += alpha * (tap_l - lp_l_);
        lp_r_ += alpha * (tap_r - lp_r_);

        float fb = std::clamp(dly_fb, 0.0f, 0.85f);
        delay_l_[d_write_] = std::tanh(sig_l + lp_r_ * fb);
        delay_r_[d_write_] = std::tanh(sig_r + lp_l_ * fb);
        d_write_ = (d_write_ + 1) % delay_l_.size();

        float mix = std::clamp(dly_mix, 0.0f, 1.0f);
        out_l = std::clamp(sig_l * (1.0f - 0.3f * mix) + lp_l_ * mix, -1.0f, 1.0f);
        out_r = std::clamp(sig_r * (1.0f - 0.3f * mix) + lp_r_ * mix, -1.0f, 1.0f);
    }

private:
    static float ReadInterp(const std::vector<float>& buf, size_t w, float delay_samples) {
        size_t sz = buf.size();
        float r = (float)w - delay_samples;
        while (r < 0.0f) r += (float)sz;
        size_t i0 = ((size_t)r) % sz;
        size_t i1 = (i0 + 1) % sz;
        float frac = r - std::floor(r);
        return buf[i0] * (1.0f - frac) + buf[i1] * frac;
    }

    float sr_ = 48000.0f, lfo_ = 0.0f, lp_l_ = 0.0f, lp_r_ = 0.0f;
    size_t c_write_ = 0, d_write_ = 0;
    std::vector<float> chorus_buf_, delay_l_, delay_r_;
};

} // namespace swiss
