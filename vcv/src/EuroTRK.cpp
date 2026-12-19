#include "plugin.hpp"
#include <cstdio>
#include <cstring>
extern "C" {
#include "tracker.h"
}

static struct EuroTRK16* g_vcv_inst = nullptr;

struct EuroTRK16 : Module {
    enum ParamId { PLAY_PARAM, STOP_PARAM, PAT_PARAM, GROOVE_PARAM, BPM_PARAM, CVPOL_PARAM, PRESET_PARAM, PARAMS_LEN };
    enum InputId { CLK_INPUT, RST_INPUT, INPUTS_LEN };
    enum OutputId { VOCT_OUTPUT, GATE_OUTPUT, CVMOD_OUTPUT, CLK_OUTPUT, OUTPUTS_LEN };
    enum LightId { PLAY_LIGHT, LIGHTS_LEN };

    float voct[16] = {};
    float gate[16] = {};
    float cvmod[16] = {};
    dsp::SchmittTrigger playTrig, stopTrig, patTrig, grvTrig, polTrig, preTrig, clkTrig, rstTrig;
    dsp::PulseGenerator clkPulse;
    uint32_t msAcc = 0, msNow = 0;

    EuroTRK16() {
        config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
        configButton(PLAY_PARAM, "Play");
        configButton(STOP_PARAM, "Stop");
        configButton(PAT_PARAM, "Pattern P1/P2");
        configButton(GROOVE_PARAM, "Velocity Groove");
        configParam(BPM_PARAM, 40.f, 240.f, 120.f, "BPM");
        configButton(CVPOL_PARAM, "CVMOD Polarity");
        configButton(PRESET_PARAM, "Genre Preset");
        configInput(CLK_INPUT, "External 24 PPQN Clock");
        configInput(RST_INPUT, "Reset");
        configOutput(VOCT_OUTPUT, "Polyphonic 1V/Oct (16 ch)");
        configOutput(GATE_OUTPUT, "Polyphonic Gate (16 ch)");
        configOutput(CVMOD_OUTPUT, "Polyphonic 14-bit CVMOD (16 ch)");
        configOutput(CLK_OUTPUT, "Clock Out");
        g_vcv_inst = this;
        trk_init();
    }

    void onMidi(uint8_t st, uint8_t d1, uint8_t d2) {
        uint8_t cmd = st & 0xF0u, ch = st & 0x0Fu;
        if (cmd == 0x90u && d2 > 0u) {
            voct[ch] = ((float)d1 - 60.f) / 12.f;
            gate[ch] = 10.f;
        } else if (cmd == 0x80u || (cmd == 0x90u && d2 == 0u)) {
            gate[ch] = 0.f;
        } else if (cmd == 0xE0u) {
            uint16_t v14 = (uint16_t)(d1 & 0x7Fu) | ((uint16_t)(d2 & 0x7Fu) << 7);
            cvmod[ch] = ((float)v14 - 8192.f) / 8192.f * 5.f;
        }
    }

    void process(const ProcessArgs& args) override {
        g_vcv_inst = this;
        trk_song_file_t* s = g_trk.active_slot ? &g_trk.slot_b : &g_trk.slot_a;
        if (playTrig.process(params[PLAY_PARAM].getValue())) trk_play();
        if (stopTrig.process(params[STOP_PARAM].getValue())) { trk_stop(msNow); std::memset(gate, 0, sizeof(gate)); }
        if (patTrig.process(params[PAT_PARAM].getValue())) trk_queue_pattern(g_trk.sel_pattern ^ 1u);
        if (grvTrig.process(params[GROOVE_PARAM].getValue())) { static uint8_t g = 0; trk_tool_vel_groove(g); g = (g + 1u) & 3u; }
        if (polTrig.process(params[CVPOL_PARAM].getValue())) { uint8_t t = g_trk.sel_track & 15u; trk_tool_cv_pol((g_trk.cv_pol[t] + 1u) % 3u); }
        if (preTrig.process(params[PRESET_PARAM].getValue())) { static uint8_t p = 0; trk_tool_preset(p); p = (p + 1u) & 3u; }
        if (rstTrig.process(inputs[RST_INPUT].getVoltage())) { trk_stop(msNow); trk_play(); }

        if (!inputs[CLK_INPUT].isConnected()) {
            s->bpm = (uint16_t)params[BPM_PARAM].getValue();
        } else if (clkTrig.process(inputs[CLK_INPUT].getVoltage())) {
            trk_midi_rx_realtime(0xF8u, msNow);
        }

        uint32_t sr = (uint32_t)(args.sampleRate > 1000.f ? args.sampleRate : 44100.f);
        msAcc += 1000u;
        if (msAcc >= sr) { msNow += msAcc / sr; msAcc %= sr; }
        trk_tick(1u, sr);

        outputs[VOCT_OUTPUT].setChannels(16);
        outputs[GATE_OUTPUT].setChannels(16);
        outputs[CVMOD_OUTPUT].setChannels(16);
        for (int c = 0; c < 16; c++) {
            outputs[VOCT_OUTPUT].setVoltage(voct[c], c);
            outputs[GATE_OUTPUT].setVoltage(gate[c], c);
            outputs[CVMOD_OUTPUT].setVoltage(cvmod[c], c);
        }
        outputs[CLK_OUTPUT].setVoltage(clkPulse.process(args.sampleTime) ? 10.f : 0.f);
        lights[PLAY_LIGHT].setBrightness(g_trk.playing ? 1.f : 0.f);
    }
};

extern "C" void trk_hw_midi_send(uint8_t status, uint8_t d1, uint8_t d2) {
    if (g_vcv_inst) g_vcv_inst->onMidi(status, d1, d2);
}
extern "C" void trk_hw_midi_realtime(uint8_t msg) {
    if (g_vcv_inst && msg == 0xF8u) g_vcv_inst->clkPulse.trigger(1e-3f);
}

struct EuroTRK16Widget : ModuleWidget {
    EuroTRK16Widget(EuroTRK16* module) {
        setModule(module);
        setPanel(createPanel(asset::plugin(pluginInstance, "res/EuroTRK.svg")));
        addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, 0)));
        addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
        addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
        addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

        addParam(createParamCentered<VCVButton>(mm2px(Vec(15.f, 62.f)), module, EuroTRK16::PLAY_PARAM));
        addParam(createParamCentered<VCVButton>(mm2px(Vec(35.f, 62.f)), module, EuroTRK16::STOP_PARAM));
        addParam(createParamCentered<VCVButton>(mm2px(Vec(56.f, 62.f)), module, EuroTRK16::PAT_PARAM));
        addParam(createParamCentered<VCVButton>(mm2px(Vec(76.f, 62.f)), module, EuroTRK16::GROOVE_PARAM));

        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(20.f, 83.f)), module, EuroTRK16::BPM_PARAM));
        addParam(createParamCentered<VCVButton>(mm2px(Vec(52.f, 83.f)), module, EuroTRK16::CVPOL_PARAM));
        addParam(createParamCentered<VCVButton>(mm2px(Vec(74.f, 83.f)), module, EuroTRK16::PRESET_PARAM));

        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(20.f, 103.f)), module, EuroTRK16::CLK_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(45.f, 103.f)), module, EuroTRK16::RST_INPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(72.f, 103.f)), module, EuroTRK16::CLK_OUTPUT));

        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(20.f, 120.f)), module, EuroTRK16::VOCT_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(46.f, 120.f)), module, EuroTRK16::GATE_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(72.f, 120.f)), module, EuroTRK16::CVMOD_OUTPUT));
    }
};

Model* modelEuroTRK16 = createModel<EuroTRK16, EuroTRK16Widget>("EuroTRK16");
