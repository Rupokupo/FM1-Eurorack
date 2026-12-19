#include <cassert>
#include <cstdio>
#include "src/plugin.cpp"
#include "src/EuroTRK.cpp"

int main() {
    EuroTRK16 mod;
    trk_song_file_t* s = &g_trk.slot_a;
    s->patterns[0].tracks[0].steps[0].active = 1u;
    s->patterns[0].tracks[0].steps[0].note = 72u; /* C5 -> +1.0V */
    s->patterns[0].tracks[0].steps[0].prob_2pct = 50u;
    s->patterns[0].tracks[1].type = TRK_TYPE_CVMOD;
    s->patterns[0].tracks[1].midi_ch = 1u;
    s->patterns[0].tracks[1].steps[0].active = 1u;
    s->patterns[0].tracks[1].steps[0].cc_mod = 3u;
    s->patterns[0].tracks[1].steps[0].accent = 2u;
    s->patterns[0].tracks[1].steps[0].prob_2pct = 50u;

    mod.params[EuroTRK16::PLAY_PARAM].setValue(10.f);
    Module::ProcessArgs args;
    for (int i = 0; i < 64; i++) mod.process(args);

    assert(std::fabs(mod.outputs[EuroTRK16::VOCT_OUTPUT].getVoltage(0) - 1.0f) < 0.01f);
    assert(mod.outputs[EuroTRK16::GATE_OUTPUT].getVoltage(0) > 9.9f);
    assert(mod.outputs[EuroTRK16::CVMOD_OUTPUT].getVoltage(1) > 4.9f);

    mod.params[EuroTRK16::PLAY_PARAM].setValue(0.f);
    mod.params[EuroTRK16::STOP_PARAM].setValue(10.f);
    mod.process(args);
    assert(mod.outputs[EuroTRK16::GATE_OUTPUT].getVoltage(0) == 0.f);

    std::printf("ALL VCV RACK 2 MODULE TESTS PASSED! (V/Oct=+1.0V, Gate=+10V, CVMOD=+5.0V)\n");
    return 0;
}
