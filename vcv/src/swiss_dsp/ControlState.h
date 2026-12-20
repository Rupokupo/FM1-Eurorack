#pragma once

namespace swiss {

struct ControlState {
    // Tonhojd och modulation
    float pitch_hz = 110.0f;      // Basfrekvens i Hz
    float fm_amount = 0.0f;       // 0.0 - 1.0
    
    // Vanster modul (Model 100M-SA - Eurorack-rattarna)
    float cutoff = 0.55f;         // 0.0 - 1.0
    float resonance = 0.25f;      // 0.0 - 1.0
    float drive_fold = 0.2f;      // 0.0 - 1.0
    float shape = 0.5f;           // 0.0 - 1.0
    float env_decay = 0.35f;      // 0.0 - 1.0 (Snabb Decay / LPG)
    float att1_cut = 0.5f;        // 0.0 - 1.0 (Env -> Cutoff)
    float att2_res = 0.0f;        // 0.0 - 1.0 (Mod depth)
    float macro = 0.25f;          // 0.0 - 1.0 (Rostspecifik)
    
    int mode_type = 0;            // 0=LP, 1=BP, 2=HP
    int octave_sub = 0;           // -1, 0, +1
    bool gate = false;            // Tangent/Gate aktiv
    bool ping_trig = false;       // Kort puls (1 sample) for Strike/Ping
    
    // Normaliserade Switching Jacks
    bool ext_filter_in = false;
    bool ext_vca_in = false;

    // Hoger modul (Model 100M-EXP - VST ADSR, LFO & Mixer)
    float env_attack = 0.02f;     // 0.0 - 1.0
    float env_sustain = 0.75f;    // 0.0 - 1.0
    float env_release = 0.25f;    // 0.0 - 1.0
    float lfo_rate = 0.25f;       // 0.0 - 1.0 (0.1 Hz -> 25 Hz)
    float lfo_to_cut = 0.0f;      // 0.0 - 1.0
    float lfo_to_pitch = 0.0f;    // 0.0 - 1.0 (Vibrato / FM)
    float glide = 0.0f;           // 0.0 - 1.0 (Portamento)
    float sub_mix = 0.0f;         // 0.0 - 1.0 (Extra Sub-oscillator mix)
    float master_vol = 0.85f;     // 0.0 - 1.0
};

} // namespace swiss
