#include "plugin.hpp"
#include <algorithm>
#if __cplusplus < 201703L
namespace std { template<class T> constexpr const T& clamp(const T& v, const T& lo, const T& hi) { return v < lo ? lo : (hi < v ? hi : v); } }
#endif
#include "swiss_dsp/SynthEngine.h"
#include <cstdio>
#include <cstring>
#include <cmath>
#include <algorithm>

struct SwissArmySynth : Module {
    enum ParamId {
        ENGINE_PARAM, MODE_PARAM, OCT_PARAM, PING_PARAM,
        CUTOFF_PARAM, RES_PARAM, DRIVE_PARAM, SHAPE_PARAM,
        MACRO_PARAM, FM_PARAM, ENVCUT_PARAM, MODRES_PARAM,
        ATK_PARAM, DEC_PARAM, SUS_PARAM, REL_PARAM,
        LFORATE_PARAM, LFOCUT_PARAM, LFOPITCH_PARAM, GLIDE_PARAM,
        SUB_PARAM, MASTER_PARAM, PARAMS_LEN
    };
    enum InputId {
        VOCT_INPUT, GATE_INPUT, PING_INPUT, ENGINE_CV_INPUT,
        CUTOFF_CV_INPUT, RES_CV_INPUT, MOD_CV_INPUT, EXT_FILT_INPUT,
        EXT_VCA_INPUT, INPUTS_LEN
    };
    enum OutputId { MAIN_OUTPUT, VCO_OUTPUT, FILT_OUTPUT, ENV_OUTPUT, OUTPUTS_LEN };
    enum LightId { PING_LIGHT, LIGHTS_LEN };

    swiss::SynthEngine engines[16];
    dsp::SchmittTrigger tMode, tOct, tPing, tPingIn[16];
    int modeType = 0, octSub = 0, activeCh = 1;
    float pingHold = 0.f, lastEnv[16] = {}, lastVo[16] = {-99.f}, cachedHz[16] = {}; uint32_t ctrlDiv = 0;

    SwissArmySynth() {
        config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
        configSwitch(ENGINE_PARAM, 0.f, 11.f, 0.f, "Synth Engine", {
            "01. 24dB LADDER", "02. SEMI-MOD 100", "03. STATE VAR 12dB", "04. POLY-5 REV",
            "05. PATCH-2600", "06. DUAL-FILT 20", "07. CMOS BUZZ", "08. MATRIX PIN",
            "09. ACID BASS 303", "10. WEST COAST LPG", "11. WAVE TABLE 80", "12. 2-OP FM"
        });
        configButton(MODE_PARAM, "Filter Mode (LP / BP / HP)");
        configButton(OCT_PARAM, "Octave (-1 / 0 / +1)");
        configButton(PING_PARAM, "Strike / Ping Trigger");
        configParam(CUTOFF_PARAM, 0.f, 1.f, 0.62f, "Filter Cutoff", "%", 0.f, 100.f);
        configParam(RES_PARAM, 0.f, 1.f, 0.28f, "Resonance", "%", 0.f, 100.f);
        configParam(DRIVE_PARAM, 0.f, 1.f, 0.22f, "Drive / Fold", "%", 0.f, 100.f);
        configParam(SHAPE_PARAM, 0.f, 1.f, 0.50f, "Osc Shape / WT", "%", 0.f, 100.f);
        configParam(MACRO_PARAM, 0.f, 1.f, 0.25f, "Voice Macro", "%", 0.f, 100.f);
        configParam(FM_PARAM, 0.f, 1.f, 0.0f, "FM Amount", "%", 0.f, 100.f);
        configParam(ENVCUT_PARAM, 0.f, 1.f, 0.45f, "Env -> Cutoff", "%", 0.f, 100.f);
        configParam(MODRES_PARAM, 0.f, 1.f, 0.35f, "Mod CV Depth", "%", 0.f, 100.f);
        configParam(ATK_PARAM, 0.f, 1.f, 0.03f, "Attack", "%", 0.f, 100.f);
        configParam(DEC_PARAM, 0.f, 1.f, 0.38f, "Decay", "%", 0.f, 100.f);
        configParam(SUS_PARAM, 0.f, 1.f, 0.72f, "Sustain", "%", 0.f, 100.f);
        configParam(REL_PARAM, 0.f, 1.f, 0.28f, "Release", "%", 0.f, 100.f);
        configParam(LFORATE_PARAM, 0.f, 1.f, 0.25f, "LFO Rate", "%", 0.f, 100.f);
        configParam(LFOCUT_PARAM, 0.f, 1.f, 0.0f, "LFO -> Cutoff", "%", 0.f, 100.f);
        configParam(LFOPITCH_PARAM, 0.f, 1.f, 0.0f, "LFO -> Pitch", "%", 0.f, 100.f);
        configParam(GLIDE_PARAM, 0.f, 1.f, 0.0f, "Glide / Portamento", "%", 0.f, 100.f);
        configParam(SUB_PARAM, 0.f, 1.f, 0.15f, "Sub Oscillator", "%", 0.f, 100.f);
        configParam(MASTER_PARAM, 0.f, 1.f, 0.85f, "Master Volume", "%", 0.f, 100.f);

        configInput(VOCT_INPUT, "1V/Oct Pitch (1-16 ch)"); configInput(GATE_INPUT, "Gate (1-16 ch)");
        configInput(PING_INPUT, "Ping / Strike Gate"); configInput(ENGINE_CV_INPUT, "Engine Select CV");
        configInput(CUTOFF_CV_INPUT, "Cutoff CV"); configInput(RES_CV_INPUT, "Resonance CV");
        configInput(MOD_CV_INPUT, "14-bit CVMOD In (from EuroTRK)");
        configInput(EXT_FILT_INPUT, "External Filter Audio In"); configInput(EXT_VCA_INPUT, "External VCA Audio In");
        configOutput(MAIN_OUTPUT, "Main Polyphonic Audio Out (5V)"); configOutput(VCO_OUTPUT, "Raw VCO Out (5V)");
        configOutput(FILT_OUTPUT, "Filter Out (5V)"); configOutput(ENV_OUTPUT, "ADSR Envelope Out (0-10V)");
        for (int i = 0; i < 16; ++i) engines[i].Init(48000.f);
    }
    void onSampleRateChange(const SampleRateChangeEvent& e) override {
        for (int i = 0; i < 16; ++i) engines[i].Init(e.sampleRate);
    }
    void process(const ProcessArgs& args) override {
        if (tMode.process(params[MODE_PARAM].getValue())) modeType = (modeType + 1) % 3;
        if (tOct.process(params[OCT_PARAM].getValue())) octSub = (octSub == 0) ? 1 : ((octSub == 1) ? -1 : 0);
        bool manPing = tPing.process(params[PING_PARAM].getValue());
        if (manPing) pingHold = 0.08f;
        if (pingHold > 0.f) pingHold = std::max(0.f, pingHold - args.sampleTime);

        int ch = std::max(1, std::max(inputs[VOCT_INPUT].getChannels(), inputs[GATE_INPUT].getChannels()));
        if (ch > 16) ch = 16;
        activeCh = ch;

        int baseEng = (int)std::round(params[ENGINE_PARAM].getValue());
        float engCv = inputs[ENGINE_CV_INPUT].getVoltage() * 1.2f;
        int eIdx = std::clamp((int)std::round(baseEng + engCv), 0, 11);

        outputs[MAIN_OUTPUT].setChannels(ch); outputs[VCO_OUTPUT].setChannels(ch);
        outputs[FILT_OUTPUT].setChannels(ch); outputs[ENV_OUTPUT].setChannels(ch);

        bool updCtrl = ((++ctrlDiv & 7u) == 1u);
        for (int c = 0; c < ch; ++c) {
            bool gHigh = inputs[GATE_INPUT].getPolyVoltage(c) >= 1.f;
            bool trigP = manPing || tPingIn[c].process(inputs[PING_INPUT].getPolyVoltage(c));
            if (!gHigh && !trigP && lastEnv[c] <= 0.0001f && !inputs[EXT_FILT_INPUT].isConnected() && !inputs[EXT_VCA_INPUT].isConnected()) {
                outputs[MAIN_OUTPUT].setVoltage(0.f, c); outputs[VCO_OUTPUT].setVoltage(0.f, c);
                outputs[FILT_OUTPUT].setVoltage(0.f, c); outputs[ENV_OUTPUT].setVoltage(0.f, c);
                continue;
            }
            engines[c].SetVoiceIndex(eIdx);
            swiss::ControlState st;
            float vo = inputs[VOCT_INPUT].getPolyVoltage(c);
            if (updCtrl || std::abs(vo - lastVo[c]) > 1e-5f) { lastVo[c] = vo; cachedHz[c] = 261.6256f * std::pow(2.f, vo); }
            st.pitch_hz = cachedHz[c];
            st.fm_amount = params[FM_PARAM].getValue();
            float modCv = inputs[MOD_CV_INPUT].getPolyVoltage(c) * 0.2f * params[MODRES_PARAM].getValue();
            float cutCv = inputs[CUTOFF_CV_INPUT].getPolyVoltage(c) * 0.1f;
            float resCv = inputs[RES_CV_INPUT].getPolyVoltage(c) * 0.1f;
            st.cutoff = std::clamp(params[CUTOFF_PARAM].getValue() + cutCv + modCv, 0.f, 1.f);
            st.resonance = std::clamp(params[RES_PARAM].getValue() + resCv + modCv * 0.5f, 0.f, 0.98f);
            st.drive_fold = params[DRIVE_PARAM].getValue();
            st.shape = params[SHAPE_PARAM].getValue();
            st.macro = params[MACRO_PARAM].getValue();
            st.att1_cut = params[ENVCUT_PARAM].getValue();
            st.att2_res = params[MODRES_PARAM].getValue();
            st.env_attack = params[ATK_PARAM].getValue();
            st.env_decay = params[DEC_PARAM].getValue();
            st.env_sustain = params[SUS_PARAM].getValue();
            st.env_release = params[REL_PARAM].getValue();
            st.lfo_rate = params[LFORATE_PARAM].getValue();
            st.lfo_to_cut = params[LFOCUT_PARAM].getValue();
            st.lfo_to_pitch = params[LFOPITCH_PARAM].getValue();
            st.glide = params[GLIDE_PARAM].getValue();
            st.sub_mix = params[SUB_PARAM].getValue();
            st.master_vol = params[MASTER_PARAM].getValue();
            st.mode_type = modeType;
            st.octave_sub = octSub;
            st.gate = gHigh;
            st.ping_trig = trigP;
            st.ext_filter_in = inputs[EXT_FILT_INPUT].isConnected();
            st.ext_vca_in = inputs[EXT_VCA_INPUT].isConnected();

            swiss::AudioFrame af = engines[c].Process(st, inputs[EXT_FILT_INPUT].getPolyVoltage(c) * 0.2f, inputs[EXT_VCA_INPUT].getPolyVoltage(c) * 0.2f);
            outputs[MAIN_OUTPUT].setVoltage(af.main_out * 5.f, c);
            outputs[VCO_OUTPUT].setVoltage(af.vco_out * 5.f, c);
            outputs[FILT_OUTPUT].setVoltage(af.filter_out * 5.f, c);
            lastEnv[c] = af.env_out;
            outputs[ENV_OUTPUT].setVoltage(af.env_out * 10.f, c);
        }
        lights[PING_LIGHT].setBrightness(pingHold > 0.f ? 1.f : 0.f);
    }
};
struct SwissSynthDisplay : TransparentWidget {
    SwissArmySynth* mod;
    SwissSynthDisplay(SwissArmySynth* m) : mod(m) {}
    void txt(NVGcontext* vg, float xm, float ym, float sz, NVGcolor col, int al, const char* s) {
        Vec p = mm2px(Vec(xm, ym)); nvgFontSize(vg, sz); nvgFillColor(vg, col); nvgTextAlign(vg, al); nvgText(vg, p.x, p.y, s, nullptr);
    }
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
        NVGcontext* vg = args.vg;
        NVGcolor cyan = nvgRGB(124,232,255), lbl = nvgRGB(190,205,225), dim = nvgRGB(120,135,155), grn = nvgRGB(110,255,145);
        Vec sp = mm2px(Vec(5.5f, 7.0f)), ss = mm2px(Vec(131.24f, 15.9f));
        nvgBeginPath(vg); nvgRoundedRect(vg, sp.x, sp.y, ss.x, ss.y, 2.5f); nvgFillColor(vg, nvgRGB(38,41,46)); nvgFill(vg);
        static const char* kCleanNames[12] = {"01. 24dB LADDER","02. SEMI-MOD 100","03. STATE VAR 12dB","04. POLY-5 REV","05. PATCH-2600","06. DUAL-FILT 20","07. CMOS BUZZ","08. MATRIX PIN","09. ACID BASS 303","10. WEST COAST LPG","11. WAVE TABLE 80","12. 2-OP FM"}; int eIdx = mod ? mod->engines[0].GetVoiceIndex() : 0; const char* vname = kCleanNames[eIdx];
        static const char* MN[3] = {"LP", "BP", "HP"};
        int m = mod ? mod->modeType : 0, o = mod ? mod->octSub : 0, ch = mod ? mod->activeCh : 1;
        char top[80], sub[80];
        std::snprintf(top, 80, "SYNTHHORD-12  |  %s", vname);
        std::snprintf(sub, 80, "FILTER: %s  |  OCT: %+d  |  VOICES: %d POLY  |  CREAMY 4x DSP", MN[m], o, ch);
        txt(vg, 8.f, 13.8f, 10.2f, cyan, NVG_ALIGN_LEFT, top);
        txt(vg, 8.f, 20.4f, 8.0f, grn, NVG_ALIGN_LEFT, sub);

        static const char* L1[6] = {"ENGINE", "MODE", "OCT", "PING", "CUTOFF", "RES"};
        static const char* L2[6] = {"DRIVE", "SHAPE", "MACRO", "FM AMT", "ENV>CUT", "MOD>RES"};
        static const char* L3[6] = {"ATTACK", "DECAY", "SUSTAIN", "RELEASE", "LFO RT", "LFO>CUT"};
        static const char* L4[4] = {"LFO>PT", "GLIDE", "SUB MIX", "MASTER"};
        for (int i = 0; i < 6; i++) {
            float x = 16.f + i * 22.f;
            txt(vg, x, 29.5f, 7.3f, i == 0 ? cyan : lbl, NVG_ALIGN_CENTER, L1[i]);
            txt(vg, x, 44.5f, 7.3f, lbl, NVG_ALIGN_CENTER, L2[i]);
            txt(vg, x, 59.5f, 7.3f, lbl, NVG_ALIGN_CENTER, L3[i]);
        }
        for (int i = 0; i < 4; i++) txt(vg, 16.f + i * 22.f, 74.5f, 7.3f, i == 3 ? cyan : lbl, NVG_ALIGN_CENTER, L4[i]);

        static const char* JI[7] = {"V/OCT", "GATE", "PING", "ENG CV", "CUT CV", "RES CV", "MOD CV"};
        for (int i = 0; i < 7; i++) txt(vg, 14.f + i * 19.f, 96.f, 7.0f, i == 6 ? grn : dim, NVG_ALIGN_CENTER, JI[i]);
        static const char* JO[6] = {"EXT FLT", "EXT VCA", "VCO OUT", "FLT OUT", "ENV OUT", "MAIN OUT"};
        for (int i = 0; i < 6; i++) txt(vg, 16.f + i * 22.f, 110.f, 7.0f, i >= 2 ? cyan : dim, NVG_ALIGN_CENTER, JO[i]);
    }
};
struct SwissArmySynthWidget : ModuleWidget {
    SwissArmySynthWidget(SwissArmySynth* module) {
        setModule(module); setPanel(createPanel(asset::plugin(pluginInstance, "res/SwissArmySynth.svg")));
        addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, 0))); addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
        addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH))); addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
        auto* disp = new SwissSynthDisplay(module); disp->box.pos = Vec(0, 0); disp->box.size = box.size; addChild(disp);

        addParam(createParamCentered<RoundBlackSnapKnob>(mm2px(Vec(16.f, 35.5f)), module, SwissArmySynth::ENGINE_PARAM));
        addParam(createParamCentered<VCVButton>(mm2px(Vec(38.f, 35.5f)), module, SwissArmySynth::MODE_PARAM));
        addParam(createParamCentered<VCVButton>(mm2px(Vec(60.f, 35.5f)), module, SwissArmySynth::OCT_PARAM));
        addParam(createParamCentered<VCVButton>(mm2px(Vec(82.f, 35.5f)), module, SwissArmySynth::PING_PARAM));
        addChild(createLightCentered<SmallLight<RedLight>>(mm2px(Vec(89.f, 35.5f)), module, SwissArmySynth::PING_LIGHT));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(104.f, 35.5f)), module, SwissArmySynth::CUTOFF_PARAM));
        addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(126.f, 35.5f)), module, SwissArmySynth::RES_PARAM));

        int r2[6] = {SwissArmySynth::DRIVE_PARAM, SwissArmySynth::SHAPE_PARAM, SwissArmySynth::MACRO_PARAM, SwissArmySynth::FM_PARAM, SwissArmySynth::ENVCUT_PARAM, SwissArmySynth::MODRES_PARAM};
        int r3[6] = {SwissArmySynth::ATK_PARAM, SwissArmySynth::DEC_PARAM, SwissArmySynth::SUS_PARAM, SwissArmySynth::REL_PARAM, SwissArmySynth::LFORATE_PARAM, SwissArmySynth::LFOCUT_PARAM};
        for (int i = 0; i < 6; i++) {
            addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(16.f + i * 22.f, 50.5f)), module, r2[i]));
            addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(16.f + i * 22.f, 65.5f)), module, r3[i]));
        }
        int r4[4] = {SwissArmySynth::LFOPITCH_PARAM, SwissArmySynth::GLIDE_PARAM, SwissArmySynth::SUB_PARAM, SwissArmySynth::MASTER_PARAM};
        for (int i = 0; i < 4; i++) addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(16.f + i * 22.f, 80.5f)), module, r4[i]));

        int ji[7] = {SwissArmySynth::VOCT_INPUT, SwissArmySynth::GATE_INPUT, SwissArmySynth::PING_INPUT, SwissArmySynth::ENGINE_CV_INPUT, SwissArmySynth::CUTOFF_CV_INPUT, SwissArmySynth::RES_CV_INPUT, SwissArmySynth::MOD_CV_INPUT};
        for (int i = 0; i < 7; i++) addInput(createInputCentered<PJ301MPort>(mm2px(Vec(14.f + i * 19.f, 101.5f)), module, ji[i]));

        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(16.f, 115.5f)), module, SwissArmySynth::EXT_FILT_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(38.f, 115.5f)), module, SwissArmySynth::EXT_VCA_INPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(60.f, 115.5f)), module, SwissArmySynth::VCO_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(82.f, 115.5f)), module, SwissArmySynth::FILT_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(104.f, 115.5f)), module, SwissArmySynth::ENV_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(126.f, 115.5f)), module, SwissArmySynth::MAIN_OUTPUT));
    }
};
Model* modelSwissArmySynth = createModel<SwissArmySynth, SwissArmySynthWidget>("SwissArmySynth");
