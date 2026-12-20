#include "plugin.hpp"
#include <cstdio>
#include <cmath>
#include <algorithm>

static inline float drum_tanh(float x) {
    if (x > 2.8f) return 1.f; if (x < -2.8f) return -1.f;
    float x2 = x * x; return x * (27.f + x2) / (27.f + 9.f * x2);
}
static inline void dtxt(NVGcontext* vg, Widget* w, float xm, float ym, float sz, NVGcolor col, const char* s) {
    Vec p = mm2px(Vec(xm, ym)); nvgFontSize(vg, sz); nvgFillColor(vg, col); nvgTextAlign(vg, NVG_ALIGN_CENTER); nvgText(vg, p.x, p.y, s, nullptr);
}

struct EuroKick80 : Module {
    enum ParamId { TUNE_P, DECAY_P, PENV_P, DRIVE_P, CLICK_P, TRIG_B, PARAMS_LEN };
    enum InputId { TRIG_I, ACC_I, TUNE_I, INPUTS_LEN };
    enum OutputId { OUT_O, OUTPUTS_LEN };
    enum LightId { TRIG_L, LIGHTS_LEN };
    dsp::SchmittTrigger tIn, tBtn;
    float ph = 0.f, aEnv = 0.f, pEnv = 0.f, cEnv = 0.f, acc = 1.f, led = 0.f;
    EuroKick80() {
        config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
        configParam(TUNE_P, 32.f, 110.f, 48.f, "Tune", " Hz"); configParam(DECAY_P, 0.05f, 1.4f, 0.42f, "Decay", " s");
        configParam(PENV_P, 0.f, 1.f, 0.55f, "Pitch Sweep"); configParam(DRIVE_P, 0.f, 1.f, 0.35f, "Analog Drive");
        configParam(CLICK_P, 0.f, 1.f, 0.30f, "Punch Click"); configButton(TRIG_B, "Manual Trigger");
        configInput(TRIG_I, "Trigger In"); configInput(ACC_I, "Accent / CV In"); configInput(TUNE_I, "1V/Oct Tune");
        configOutput(OUT_O, "Kick Audio Out (5V)");
    }
    void process(const ProcessArgs& args) override {
        if (tIn.process(inputs[TRIG_I].getVoltage()) || tBtn.process(params[TRIG_B].getValue())) {
            ph = 0.f; aEnv = 1.f; pEnv = 1.f; cEnv = 1.f; led = 0.06f;
            acc = inputs[ACC_I].isConnected() ? std::max(0.3f, std::min(1.5f, 0.6f + inputs[ACC_I].getVoltage() * 0.18f)) : 1.f;
        }
        if (led > 0.f) led = std::max(0.f, led - args.sampleTime);
        lights[TRIG_L].setBrightness(led > 0.f ? 1.f : 0.f);
        if (aEnv < 0.0001f) { outputs[OUT_O].setVoltage(0.f); return; }
        float baseHz = params[TUNE_P].getValue() * std::pow(2.f, inputs[TUNE_I].getVoltage());
        float hz = baseHz * (1.f + params[PENV_P].getValue() * 4.2f * pEnv);
        ph += hz * args.sampleTime; if (ph >= 1.f) ph -= 1.f;
        float body = std::sin(6.2831853f * ph);
        float click = std::sin(6.2831853f * ph * 3.5f) * cEnv * params[CLICK_P].getValue() * 0.7f;
        float sig = drum_tanh((body + click) * (1.1f + params[DRIVE_P].getValue() * 3.2f) * acc) * aEnv;
        aEnv *= std::exp(-args.sampleTime / params[DECAY_P].getValue());
        pEnv *= std::exp(-args.sampleTime / 0.032f);
        cEnv *= std::exp(-args.sampleTime / 0.004f);
        outputs[OUT_O].setVoltage(sig * 5.f);
    }
};
struct EuroSnare80 : Module {
    enum ParamId { TUNE_P, TONE_P, SNAP_P, DECAY_P, CLAP_P, TRIG_B, PARAMS_LEN };
    enum InputId { TRIG_I, ACC_I, TUNE_I, INPUTS_LEN };
    enum OutputId { OUT_O, OUTPUTS_LEN };
    enum LightId { TRIG_L, LIGHTS_LEN };
    dsp::SchmittTrigger tIn, tBtn;
    uint32_t rng = 123456789u;
    float ph1 = 0.f, ph2 = 0.f, bEnv = 0.f, nEnv = 0.f, hp = 0.f, lp = 0.f, acc = 1.f, led = 0.f, clapT = 0.f;
    EuroSnare80() {
        config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
        configParam(TUNE_P, 110.f, 320.f, 185.f, "Body Tune", " Hz"); configParam(TONE_P, 0.f, 1.f, 0.55f, "Noise Tone");
        configParam(SNAP_P, 0.f, 1.f, 0.65f, "Snappy / Wire"); configParam(DECAY_P, 0.04f, 0.8f, 0.22f, "Decay", " s");
        configParam(CLAP_P, 0.f, 1.f, 0.0f, "808 Clap Burst"); configButton(TRIG_B, "Manual Trigger");
        configInput(TRIG_I, "Trigger In"); configInput(ACC_I, "Accent / CV In"); configInput(TUNE_I, "1V/Oct Tune");
        configOutput(OUT_O, "Snare/Clap Out (5V)");
    }
    void process(const ProcessArgs& args) override {
        if (tIn.process(inputs[TRIG_I].getVoltage()) || tBtn.process(params[TRIG_B].getValue())) {
            ph1 = 0.f; ph2 = 0.f; bEnv = 1.f; nEnv = 1.f; clapT = 0.f; led = 0.06f;
            acc = inputs[ACC_I].isConnected() ? std::max(0.3f, std::min(1.5f, 0.6f + inputs[ACC_I].getVoltage() * 0.18f)) : 1.f;
        }
        if (led > 0.f) led = std::max(0.f, led - args.sampleTime);
        lights[TRIG_L].setBrightness(led > 0.f ? 1.f : 0.f);
        if (nEnv < 0.0001f && bEnv < 0.0001f) { outputs[OUT_O].setVoltage(0.f); return; }
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        float nz = ((float)rng / 2147483648.f) - 1.f;
        float f1 = params[TUNE_P].getValue() * std::pow(2.f, inputs[TUNE_I].getVoltage());
        ph1 += f1 * args.sampleTime; if (ph1 >= 1.f) ph1 -= 1.f;
        ph2 += (f1 * 1.48f) * args.sampleTime; if (ph2 >= 1.f) ph2 -= 1.f;
        float body = (std::sin(6.2831853f * ph1) + 0.65f * std::sin(6.2831853f * ph2)) * bEnv * (1.f - 0.55f * params[CLAP_P].getValue());
        float cut = 900.f + params[TONE_P].getValue() * 5500.f;
        float a = 1.f - std::exp(-6.2831853f * cut / args.sampleRate);
        lp += a * (nz - lp); hp = nz - lp;
        clapT += args.sampleTime;
        float burst = 1.f;
        if (params[CLAP_P].getValue() > 0.1f && clapT < 0.036f) {
            int stg = (int)(clapT / 0.011f);
            float local = std::fmod(clapT, 0.011f);
            burst = (1.f - params[CLAP_P].getValue()) + params[CLAP_P].getValue() * std::exp(-local * 180.f) * (stg < 3 ? 1.f : 0.6f);
        }
        float wire = (hp * 0.7f + lp * 0.3f) * nEnv * params[SNAP_P].getValue() * 1.35f * burst;
        float sig = drum_tanh((body + wire) * 1.25f * acc);
        bEnv *= std::exp(-args.sampleTime / 0.055f);
        nEnv *= std::exp(-args.sampleTime / params[DECAY_P].getValue());
        outputs[OUT_O].setVoltage(sig * 5.f);
    }
};

struct EuroHat80 : Module {
    enum ParamId { DEC_C_P, DEC_O_P, SHIM_P, HPF_P, TUNE_P, TRIG_B, PARAMS_LEN };
    enum InputId { TRIG_C_I, TRIG_O_I, ACC_I, INPUTS_LEN };
    enum OutputId { OUT_O, OUTPUTS_LEN };
    enum LightId { TRIG_L, LIGHTS_LEN };
    dsp::SchmittTrigger tC, tO, tBtn;
    float ph[6] = {}, env = 0.f, dec = 0.05f, hp = 0.f, bp = 0.f, acc = 1.f, led = 0.f;
    EuroHat80() {
        config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
        configParam(DEC_C_P, 0.015f, 0.25f, 0.055f, "Closed Decay", " s");
        configParam(DEC_O_P, 0.12f, 1.2f, 0.38f, "Open Decay", " s");
        configParam(SHIM_P, 0.f, 1.f, 0.50f, "Metallic Shimmer");
        configParam(HPF_P, 0.f, 1.f, 0.55f, "High-Pass Filter");
        configParam(TUNE_P, 0.6f, 1.5f, 1.0f, "Metal Pitch");
        configButton(TRIG_B, "Manual Closed Hit");
        configInput(TRIG_C_I, "Closed Hat Trig (Chokes Open)");
        configInput(TRIG_O_I, "Open Hat Trig");
        configInput(ACC_I, "Accent / CV In");
        configOutput(OUT_O, "Hi-Hat Audio Out (5V)");
    }
    void process(const ProcessArgs& args) override {
        bool hitO = tO.process(inputs[TRIG_O_I].getVoltage());
        bool hitC = tC.process(inputs[TRIG_C_I].getVoltage()) || tBtn.process(params[TRIG_B].getValue());
        if (hitO) { env = 1.f; dec = params[DEC_O_P].getValue(); led = 0.06f; }
        if (hitC) { env = 1.f; dec = params[DEC_C_P].getValue(); led = 0.04f; }
        if (hitO || hitC) acc = inputs[ACC_I].isConnected() ? std::max(0.3f, std::min(1.5f, 0.6f + inputs[ACC_I].getVoltage() * 0.18f)) : 1.f;
        if (led > 0.f) led = std::max(0.f, led - args.sampleTime);
        lights[TRIG_L].setBrightness(led > 0.f ? 1.f : 0.f);
        if (env < 0.0001f) { outputs[OUT_O].setVoltage(0.f); return; }
        static const float R[6] = {205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f};
        float metal = 0.f, pt = params[TUNE_P].getValue();
        for (int i = 0; i < 6; ++i) {
            ph[i] += (R[i] * pt) * args.sampleTime; if (ph[i] >= 1.f) ph[i] -= 1.f;
            metal += (ph[i] < 0.5f) ? 0.28f : -0.28f;
        }
        float cut = 2800.f + params[HPF_P].getValue() * 6500.f;
        float a = 1.f - std::exp(-6.2831853f * cut / args.sampleRate);
        bp += a * (metal - bp); hp = metal - bp;
        float sig = drum_tanh((hp * (0.7f + params[SHIM_P].getValue() * 0.6f)) * 1.4f * acc) * env;
        env *= std::exp(-args.sampleTime / dec);
        outputs[OUT_O].setVoltage(sig * 5.f);
    }
};
struct DrumDisp : TransparentWidget {
    const char *title, *sub, *k[5], *j[4];
    DrumDisp(const char* t, const char* s, const char* k0, const char* k1, const char* k2, const char* k3, const char* k4, const char* j0, const char* j1, const char* j2, const char* j3)
        : title(t), sub(s) { k[0]=k0; k[1]=k1; k[2]=k2; k[3]=k3; k[4]=k4; j[0]=j0; j[1]=j1; j[2]=j2; j[3]=j3; }
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
        NVGcontext* vg = args.vg;
        NVGcolor cyan = nvgRGB(255,255,255), lbl = nvgRGB(255,255,255), grn = nvgRGB(255,255,255);
        Vec sp = mm2px(Vec(4.3f, 7.0f)), ss = mm2px(Vec(42.2f, 12.9f));
        nvgBeginPath(vg); nvgRoundedRect(vg, sp.x, sp.y, ss.x, ss.y, 2.5f); nvgFillColor(vg, nvgRGB(38,41,46)); nvgFill(vg);
        dtxt(vg, this, 25.4f, 12.6f, 11.8f, cyan, title);
        dtxt(vg, this, 25.4f, 18.2f, 10.4f, grn, sub);
        float kx[5] = {15.f, 35.8f, 15.f, 35.8f, 15.f}, ky[5] = {27.5f, 27.5f, 48.5f, 48.5f, 69.5f};
        for (int i = 0; i < 5; i++) dtxt(vg, this, kx[i], ky[i], 10.6f, lbl, k[i]);
        dtxt(vg, this, 35.8f, 69.5f, 10.6f, cyan, "HIT");
        float jx[4] = {15.f, 35.8f, 15.f, 35.8f}, jy[4] = {100.5f, 100.5f, 112.5f, 112.5f};
        for (int i = 0; i < 4; i++) dtxt(vg, this, jx[i], jy[i], 10.4f, i == 3 ? cyan : lbl, j[i]);
    }
};
template <typename M>
struct EuroDrumWidget : ModuleWidget {
    EuroDrumWidget(M* m, const char* t, const char* s, const char* k0, const char* k1, const char* k2, const char* k3, const char* k4, const char* j0, const char* j1, const char* j2, const char* j3) {
        setModule(m); setPanel(createPanel(asset::plugin(pluginInstance, "res/EuroDrum.svg")));
        addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, 0))); addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
        addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH))); addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
        auto* d = new DrumDisp(t, s, k0, k1, k2, k3, k4, j0, j1, j2, j3); d->box.pos = Vec(0,0); d->box.size = box.size; addChild(d);
        float kx[5] = {15.f, 35.8f, 15.f, 35.8f, 15.f}, ky[5] = {34.5f, 34.5f, 55.5f, 55.5f, 76.5f};
        for (int i = 0; i < 5; i++) addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(kx[i], ky[i])), m, i));
        addParam(createParamCentered<VCVButton>(mm2px(Vec(35.8f, 76.5f)), m, 5));
        addChild(createLightCentered<SmallLight<RedLight>>(mm2px(Vec(42.5f, 76.5f)), m, 0));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(15.f, 105.5f)), m, 0));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(35.8f, 105.5f)), m, 1));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(15.f, 117.5f)), m, 2));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(35.8f, 117.5f)), m, M::OUT_O));
    }
};
struct EuroKick80Widget : EuroDrumWidget<EuroKick80> { EuroKick80Widget(EuroKick80* m) : EuroDrumWidget(m, "EUROKICK-80", "ANALOG BASS DRUM", "TUNE", "DECAY", "SWEEP", "DRIVE", "CLICK", "TRIG", "ACCENT", "V/OCT", "OUT") {} };
struct EuroSnare80Widget : EuroDrumWidget<EuroSnare80> { EuroSnare80Widget(EuroSnare80* m) : EuroDrumWidget(m, "EUROSNARE-80", "SNARE & 808 CLAP", "TUNE", "TONE", "SNAPPY", "DECAY", "CLAP", "TRIG", "ACCENT", "V/OCT", "OUT") {} };
struct EuroHat80Widget : EuroDrumWidget<EuroHat80> { EuroHat80Widget(EuroHat80* m) : EuroDrumWidget(m, "EUROHAT-80", "6-OSC METAL HAT", "CL DEC", "OP DEC", "SHIMMER", "HPF", "PITCH", "CL TRIG", "OP TRIG", "ACCENT", "OUT") {} };
Model* modelEuroKick80 = createModel<EuroKick80, EuroKick80Widget>("EuroKick80");
Model* modelEuroSnare80 = createModel<EuroSnare80, EuroSnare80Widget>("EuroSnare80");
Model* modelEuroHat80 = createModel<EuroHat80, EuroHat80Widget>("EuroHat80");
