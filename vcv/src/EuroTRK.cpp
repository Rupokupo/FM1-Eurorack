#include "plugin.hpp"
#include <osdialog.h>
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

    float voct[16] = {}, gate[16] = {}, cvmod[16] = {};
    uint8_t presetIdx = 0, grooveIdx = 0;
    dsp::SchmittTrigger playTrig, stopTrig, patTrig, grvTrig, polTrig, preTrig, clkTrig, rstTrig;
    dsp::PulseGenerator clkPulse;
    uint32_t msAcc = 0, msNow = 0;

    EuroTRK16() {
        config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
        configButton(PLAY_PARAM, "Play"); configButton(STOP_PARAM, "Stop");
        configButton(PAT_PARAM, "Pattern P1/P2"); configButton(GROOVE_PARAM, "Velocity Groove");
        configParam(BPM_PARAM, 40.f, 240.f, 120.f, "BPM");
        configButton(CVPOL_PARAM, "CVMOD Polarity"); configButton(PRESET_PARAM, "Genre Preset");
        configInput(CLK_INPUT, "External 24 PPQN Clock"); configInput(RST_INPUT, "Reset");
        configOutput(VOCT_OUTPUT, "Polyphonic 1V/Oct (16 ch)");
        configOutput(GATE_OUTPUT, "Polyphonic Gate (16 ch)");
        configOutput(CVMOD_OUTPUT, "Polyphonic 14-bit CVMOD (16 ch)");
        configOutput(CLK_OUTPUT, "Clock Out");
        g_vcv_inst = this; trk_init(); trk_tool_preset(0u);
    }

    void onMidi(uint8_t st, uint8_t d1, uint8_t d2) {
        uint8_t cmd = st & 0xF0u, ch = st & 0x0Fu;
        if (cmd == 0x90u && d2 > 0u) { voct[ch] = ((float)d1 - 60.f) / 12.f; gate[ch] = 10.f; }
        else if (cmd == 0x80u || (cmd == 0x90u && d2 == 0u)) gate[ch] = 0.f;
        else if (cmd == 0xE0u) {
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
        if (grvTrig.process(params[GROOVE_PARAM].getValue())) { trk_tool_vel_groove(grooveIdx); grooveIdx = (grooveIdx + 1u) & 3u; }
        if (polTrig.process(params[CVPOL_PARAM].getValue())) { uint8_t t = g_trk.sel_track & 15u; trk_tool_cv_pol((g_trk.cv_pol[t] + 1u) % 3u); }
        if (preTrig.process(params[PRESET_PARAM].getValue())) { presetIdx = (presetIdx + 1u) & 3u; trk_tool_preset(presetIdx); }
        if (rstTrig.process(inputs[RST_INPUT].getVoltage())) { trk_stop(msNow); trk_play(); }
        if (!inputs[CLK_INPUT].isConnected()) s->bpm = (uint16_t)params[BPM_PARAM].getValue();
        else if (clkTrig.process(inputs[CLK_INPUT].getVoltage())) trk_midi_rx_realtime(0xF8u, msNow);
        uint32_t sr = (uint32_t)(args.sampleRate > 1000.f ? args.sampleRate : 44100.f);
        msAcc += 1000u; if (msAcc >= sr) { msNow += msAcc / sr; msAcc %= sr; }
        trk_tick(1u, sr);
        outputs[VOCT_OUTPUT].setChannels(16); outputs[GATE_OUTPUT].setChannels(16); outputs[CVMOD_OUTPUT].setChannels(16);
        for (int c = 0; c < 16; c++) { outputs[VOCT_OUTPUT].setVoltage(voct[c], c); outputs[GATE_OUTPUT].setVoltage(gate[c], c); outputs[CVMOD_OUTPUT].setVoltage(cvmod[c], c); }
        outputs[CLK_OUTPUT].setVoltage(clkPulse.process(args.sampleTime) ? 10.f : 0.f);
        lights[PLAY_LIGHT].setBrightness(g_trk.playing ? 1.f : 0.f);
    }
};
extern "C" void trk_hw_midi_send(uint8_t st, uint8_t d1, uint8_t d2) { if (g_vcv_inst) g_vcv_inst->onMidi(st, d1, d2); }
extern "C" void trk_hw_midi_realtime(uint8_t msg) { if (g_vcv_inst && msg == 0xF8u) g_vcv_inst->clkPulse.trigger(1e-3f); }
struct EuroTRKDisplay : TransparentWidget {
    EuroTRK16* mod;
    EuroTRKDisplay(EuroTRK16* m) : mod(m) {}
    void txt(NVGcontext* vg, float x_mm, float y_mm, float sz, NVGcolor col, int al, const char* s) {
        Vec p = mm2px(Vec(x_mm, y_mm));
        nvgFontSize(vg, sz); nvgFillColor(vg, col); nvgTextAlign(vg, al); nvgText(vg, p.x, p.y, s, nullptr);
    }
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
        NVGcontext* vg = args.vg;
        NVGcolor cyan = nvgRGB(124,232,255), lbl = nvgRGB(185,200,220), dim = nvgRGB(115,130,150), grn = nvgRGB(110,255,145);
        trk_song_file_t* s = g_trk.active_slot ? &g_trk.slot_b : &g_trk.slot_a;
        uint8_t pi = g_trk.sel_pattern & 1u, cur = g_trk.cur_step[0] & 15u;
        trk_pattern_t* pat = &s->patterns[pi];

        char hdr[96];
        std::snprintf(hdr, sizeof(hdr), "EUROTRK-16 v2.4.8 | SONG:%.8s | PAT:P%u | %u BPM | [%s]", s->name, pi + 1, s->bpm, g_trk.playing ? "PLAYING" : "STOPPED");
        txt(vg, 8.f, 12.5f, 10.5f, g_trk.playing ? grn : cyan, NVG_ALIGN_LEFT, hdr);
        txt(vg, 7.5f, 18.5f, 8.2f, dim, NVG_ALIGN_LEFT, "ST");
        for (int t = 0; t < 16; t++) { char hd[4]; std::snprintf(hd, 4, "%02d", t + 1); txt(vg, 13.5f + t * 6.55f, 18.5f, 8.2f, dim, NVG_ALIGN_CENTER, hd); }

        static const char* NN[12] = {"C-","C#","D-","D#","E-","F-","F#","G-","G#","A-","A#","B-"};
        for (int r = 0; r < 16; r++) {
            float ym = 24.5f + r * 5.9f;
            NVGcolor rc = (r == cur && g_trk.playing) ? grn : lbl;
            if (r == cur && g_trk.playing) {
                Vec bp = mm2px(Vec(6.8f, ym - 3.6f)), bs = mm2px(Vec(111.4f, 5.2f));
                nvgBeginPath(vg); nvgRect(vg, bp.x, bp.y, bs.x, bs.y);
                nvgFillColor(vg, nvgRGBA(0,185,220,55)); nvgFill(vg);
            }
            char rn[4]; std::snprintf(rn, 4, "%02d", r); txt(vg, 7.5f, ym, 8.2f, rc, NVG_ALIGN_LEFT, rn);
            for (int t = 0; t < 16; t++) {
                trk_step_t* st = &pat->tracks[t].steps[r];
                char cell[6];
                if (st->tie) std::strcpy(cell, "===");
                else if (st->active) std::snprintf(cell, 6, "%s%d", NN[st->note % 12], (st->note / 12) - 1);
                else std::strcpy(cell, "---");
                txt(vg, 13.5f + t * 6.55f, ym, 8.0f, (st->active || st->tie) ? rc : dim, NVG_ALIGN_CENTER, cell);
            }
        }

        txt(vg, 150.2f, 13.f, 11.f, cyan, NVG_ALIGN_CENTER, "EUROTRK-16");
        txt(vg, 134.f, 20.f, 8.8f, lbl, NVG_ALIGN_CENTER, "PLAY");
        txt(vg, 166.f, 20.f, 8.8f, lbl, NVG_ALIGN_CENTER, "STOP");
        txt(vg, 134.f, 32.5f, 8.8f, lbl, NVG_ALIGN_CENTER, "PAT P1/2");
        txt(vg, 166.f, 32.5f, 8.8f, lbl, NVG_ALIGN_CENTER, "GROOVE");

        txt(vg, 134.f, 48.f, 8.8f, lbl, NVG_ALIGN_CENTER, "BPM");
        txt(vg, 166.f, 48.f, 8.8f, lbl, NVG_ALIGN_CENTER, "CV-POL");
        txt(vg, 150.2f, 60.5f, 8.8f, lbl, NVG_ALIGN_CENTER, "PRESET");

        txt(vg, 133.f, 74.f, 8.5f, dim, NVG_ALIGN_CENTER, "CLK IN");
        txt(vg, 150.2f, 74.f, 8.5f, dim, NVG_ALIGN_CENTER, "RST IN");
        txt(vg, 167.5f, 74.f, 8.5f, cyan, NVG_ALIGN_CENTER, "CLK OUT");

        txt(vg, 133.f, 101.f, 8.5f, cyan, NVG_ALIGN_CENTER, "V/OCT");
        txt(vg, 150.2f, 101.f, 8.5f, cyan, NVG_ALIGN_CENTER, "GATE");
        txt(vg, 167.5f, 101.f, 8.5f, cyan, NVG_ALIGN_CENTER, "CVMOD");
        txt(vg, 150.2f, 118.5f, 8.2f, dim, NVG_ALIGN_CENTER, "[16 CH POLYPHONIC]");
    }
};

struct EuroTRK16Widget : ModuleWidget {
    EuroTRK16Widget(EuroTRK16* module) {
        setModule(module); setPanel(createPanel(asset::plugin(pluginInstance, "res/EuroTRK.svg")));
        addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, 0))); addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
        addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH))); addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
        auto* disp = new EuroTRKDisplay(module); disp->box.pos = Vec(0, 0); disp->box.size = box.size; addChild(disp);

        addParam(createParamCentered<VCVButton>(mm2px(Vec(134.f, 24.5f)), module, EuroTRK16::PLAY_PARAM));
        addChild(createLightCentered<SmallLight<GreenLight>>(mm2px(Vec(127.f, 24.5f)), module, EuroTRK16::PLAY_LIGHT));
        addParam(createParamCentered<VCVButton>(mm2px(Vec(166.f, 24.5f)), module, EuroTRK16::STOP_PARAM));
        addParam(createParamCentered<VCVButton>(mm2px(Vec(134.f, 37.f)), module, EuroTRK16::PAT_PARAM));
        addParam(createParamCentered<VCVButton>(mm2px(Vec(166.f, 37.f)), module, EuroTRK16::GROOVE_PARAM));

        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(134.f, 54.5f)), module, EuroTRK16::BPM_PARAM));
        addParam(createParamCentered<VCVButton>(mm2px(Vec(166.f, 53.5f)), module, EuroTRK16::CVPOL_PARAM));
        addParam(createParamCentered<VCVButton>(mm2px(Vec(150.2f, 64.5f)), module, EuroTRK16::PRESET_PARAM));

        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(133.f, 82.f)), module, EuroTRK16::CLK_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(150.2f, 82.f)), module, EuroTRK16::RST_INPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(167.5f, 82.f)), module, EuroTRK16::CLK_OUTPUT));

        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(133.f, 109.5f)), module, EuroTRK16::VOCT_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(150.2f, 109.5f)), module, EuroTRK16::GATE_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(167.5f, 109.5f)), module, EuroTRK16::CVMOD_OUTPUT));
    }
    void appendContextMenu(Menu* menu) override {
        menu->addChild(new MenuSeparator);
        menu->addChild(createMenuItem("Load .TRK Song...", "", [=]() {
            osdialog_filters* flt = osdialog_filters_parse("EuroTRK Song:trk,TRK");
            char* path = osdialog_file(OSDIALOG_OPEN, nullptr, nullptr, flt); osdialog_filters_free(flt);
            if (path) { FILE* f = std::fopen(path, "rb"); if (f) { static uint8_t b[sizeof(trk_song_file_t)+64]; size_t n = std::fread(b,1,sizeof(b),f); std::fclose(f); trk_deserialize_song(b,(uint32_t)n); } std::free(path); }
        }));
    }
};
Model* modelEuroTRK16 = createModel<EuroTRK16, EuroTRK16Widget>("EuroTRK16");
