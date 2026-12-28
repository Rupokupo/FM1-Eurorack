#include "plugin.hpp"
#include "tracker.h"

struct EuroTRKExp : Module {
    enum ParamId { PARAMS_LEN };
    enum InputId { PAT_INPUT, TRP_INPUT, FILL_INPUT, SCENE_INPUT, INPUTS_LEN };
    enum OutputId { CLK1_OUTPUT, CLK2_OUTPUT, CLK4_OUTPUT, CLK8_OUTPUT, ENUMS(ACC_OUTPUT, 8), OUTPUTS_LEN };
    enum LightId { LINK_LIGHT, LIGHTS_LEN };
    EuroTRKExpMsg leftMsg[2], rightMsg[2];
    dsp::PulseGenerator clkPulses[4], accPulses[8];
    uint32_t clkCount = 0u;
    bool prevPlaying = false;

    EuroTRKExp() {
        config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
        configInput(PAT_INPUT, "Pattern Select P01-P64 (0-10V)");
        configInput(TRP_INPUT, "Root Transpose 1V/Oct (+/-5V)");
        configInput(FILL_INPUT, "Momentary Performance FILL Gate (>1V)");
        configInput(SCENE_INPUT, "Mute Scene Select S1-S8 (0-10V)");
        configOutput(CLK1_OUTPUT, "Master Clock /1"); configOutput(CLK2_OUTPUT, "Master Clock /2");
        configOutput(CLK4_OUTPUT, "Master Clock /4"); configOutput(CLK8_OUTPUT, "Master Clock /8");
        for (int i = 0; i < 8; i++) configOutput(ACC_OUTPUT + i, string::f("Track %d Accent Trigger", i + 1));
        leftExpander.producerMessage = &leftMsg[0]; leftExpander.consumerMessage = &leftMsg[1];
        rightExpander.producerMessage = &rightMsg[0]; rightExpander.consumerMessage = &rightMsg[1];
    }
    static bool isTrk(Module* m) { return m && m->model && m->model->slug == "EuroTRK16"; }
    void process(const ProcessArgs& args) override {
        bool hasL = isTrk(leftExpander.module), hasR = isTrk(rightExpander.module);
        EuroTRKExpMsg* inMsg = hasL ? (EuroTRKExpMsg*)leftExpander.consumerMessage : (hasR ? (EuroTRKExpMsg*)rightExpander.consumerMessage : nullptr);
        bool linked = (hasL || hasR);
        lights[LINK_LIGHT].setBrightness(linked ? 1.f : 0.f);
        if (linked && inMsg && inMsg->linked) {
            if (inMsg->playing && !prevPlaying) clkCount = 0u;
            prevPlaying = inMsg->playing;
            if (inMsg->masterClk) {
                clkPulses[0].trigger(0.002f);
                if ((clkCount % 2u) == 0u) clkPulses[1].trigger(0.002f);
                if ((clkCount % 4u) == 0u) clkPulses[2].trigger(0.002f);
                if ((clkCount % 8u) == 0u) clkPulses[3].trigger(0.002f);
                clkCount++;
            }
            for (int i = 0; i < 8; i++) if ((inMsg->accentMask >> i) & 1u) accPulses[i].trigger(0.002f);
        } else prevPlaying = false;
        for (int d = 0; d < 4; d++) outputs[CLK1_OUTPUT + d].setVoltage(clkPulses[d].process(args.sampleTime) ? 10.f : 0.f);
        for (int i = 0; i < 8; i++) outputs[ACC_OUTPUT + i].setVoltage(accPulses[i].process(args.sampleTime) ? 10.f : 0.f);
        auto fillOut = [&](EuroTRKExpMsg* out) {
            out->patConnected = inputs[PAT_INPUT].isConnected();
            out->patSelect = (uint8_t)(clamp(inputs[PAT_INPUT].getVoltage() / 10.f, 0.f, 0.9999f) * (float)TRK_PATTERNS_MAX);
            out->trpConnected = inputs[TRP_INPUT].isConnected();
            out->transposeSt = (int8_t)std::round(clamp(inputs[TRP_INPUT].getVoltage(), -5.f, 5.f) * 12.f);
            out->fillActive = inputs[FILL_INPUT].isConnected() && (inputs[FILL_INPUT].getVoltage() >= 1.f);
            out->sceneConnected = inputs[SCENE_INPUT].isConnected();
            out->sceneSelect = (uint8_t)(clamp(inputs[SCENE_INPUT].getVoltage() / 10.f, 0.f, 0.9999f) * 8.f);
        };
        if (hasL && leftExpander.producerMessage) { fillOut((EuroTRKExpMsg*)leftExpander.producerMessage); leftExpander.messageFlipRequested = true; }
        if (hasR && rightExpander.producerMessage) { fillOut((EuroTRKExpMsg*)rightExpander.producerMessage); rightExpander.messageFlipRequested = true; }
    }
};
struct EuroTRKExpPanel : TransparentWidget {
    void draw(const DrawArgs& args) override {
        NVGcontext* vg = args.vg;
        auto boxMm = [&](float x, float y, float w, float h, NVGcolor st) {
            Vec p = mm2px(Vec(x, y)), s = mm2px(Vec(w, h));
            nvgBeginPath(vg); nvgRoundedRect(vg, p.x, p.y, s.x, s.y, 4.f);
            nvgFillColor(vg, nvgRGB(22, 25, 30)); nvgFill(vg);
            nvgStrokeColor(vg, st); nvgStrokeWidth(vg, 1.1f); nvgStroke(vg);
        };
        auto outRing = [&](float x, float y) {
            Vec c = mm2px(Vec(x, y));
            nvgBeginPath(vg); nvgCircle(vg, c.x, c.y, 13.5f);
            nvgFillColor(vg, nvgRGBA(225, 232, 242, 36)); nvgFill(vg);
            nvgStrokeColor(vg, nvgRGBA(225, 232, 242, 160)); nvgStrokeWidth(vg, 1.0f); nvgStroke(vg);
        };
        auto txtMm = [&](float x, float y, float sz, NVGcolor col, int al, const char* s) {
            Vec p = mm2px(Vec(x, y)); nvgFontSize(vg, sz); nvgFillColor(vg, col); nvgTextAlign(vg, al); nvgText(vg, p.x, p.y, s, nullptr);
        };
        txtMm(30.48f, 8.8f, 11.5f, nvgRGB(235, 240, 248), NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, "EUROTRK EXP");
        txtMm(30.48f, 13.2f, 8.2f, nvgRGB(150, 195, 225), NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, "12HP EXPANDER");
        txtMm(27.0f, 17.5f, 8.2f, nvgRGB(165, 240, 190), NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE, "LINKED");
        boxMm(3.5f, 21.0f, 53.96f, 28.5f, nvgRGB(215, 175, 70));
        txtMm(30.48f, 23.6f, 8.2f, nvgRGB(245, 210, 95), NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, "CV PERFORMANCE");
        txtMm(16.5f, 28.2f, 7.5f, nvgRGB(220, 226, 235), NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, "PAT SEL");
        txtMm(44.5f, 28.2f, 7.5f, nvgRGB(220, 226, 235), NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, "ROOT TRP");
        txtMm(16.5f, 39.8f, 7.5f, nvgRGB(220, 226, 235), NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, "FILL IN");
        txtMm(44.5f, 39.8f, 7.5f, nvgRGB(220, 226, 235), NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, "SCENE CV");
        boxMm(3.5f, 51.2f, 53.96f, 28.5f, nvgRGB(85, 195, 220));
        txtMm(30.48f, 53.8f, 8.2f, nvgRGB(120, 225, 245), NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, "MASTER CLK DIV");
        txtMm(16.5f, 58.3f, 7.5f, nvgRGB(220, 226, 235), NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, "CLK /1");
        txtMm(44.5f, 58.3f, 7.5f, nvgRGB(220, 226, 235), NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, "CLK /2");
        txtMm(16.5f, 69.8f, 7.5f, nvgRGB(220, 226, 235), NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, "CLK /4");
        txtMm(44.5f, 69.8f, 7.5f, nvgRGB(220, 226, 235), NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, "CLK /8");
        boxMm(3.5f, 81.4f, 53.96f, 38.5f, nvgRGB(195, 110, 175));
        txtMm(30.48f, 84.0f, 8.2f, nvgRGB(235, 150, 215), NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, "TRACK ACCENTS");
        const char* L1[4] = {"ACC 1", "ACC 2", "ACC 3", "ACC 4"};
        const char* L2[4] = {"ACC 5", "ACC 6", "ACC 7", "ACC 8"};
        for (int i = 0; i < 4; i++) {
            txtMm(11.0f + i * 13.0f, 88.6f, 7.0f, nvgRGB(220, 226, 235), NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, L1[i]);
            txtMm(11.0f + i * 13.0f, 105.6f, 7.0f, nvgRGB(220, 226, 235), NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, L2[i]);
        }
        outRing(16.5f, 64.5f); outRing(44.5f, 64.5f); outRing(16.5f, 75.5f); outRing(44.5f, 75.5f);
        for (int i = 0; i < 8; i++) outRing(11.0f + (i % 4) * 13.0f, (i < 4) ? 95.5f : 112.5f);
        txtMm(30.48f, 124.2f, 8.8f, nvgRGB(190, 200, 215), NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, "RUPOKUPO");
    }
};

struct EuroTRKExpWidget : ModuleWidget {
    EuroTRKExpWidget(EuroTRKExp* module) {
        setModule(module);
        setPanel(createPanel(asset::plugin(pluginInstance, "res/EuroTRKExp.svg")));
        auto* pnl = new EuroTRKExpPanel(); pnl->box.pos = Vec(0, 0); pnl->box.size = box.size; addChild(pnl);
        addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, 0)));
        addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
        addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
        addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
        addChild(createLightCentered<SmallLight<GreenLight>>(mm2px(Vec(23.5f, 17.5f)), module, EuroTRKExp::LINK_LIGHT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(16.5f, 34.5f)), module, EuroTRKExp::PAT_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(44.5f, 34.5f)), module, EuroTRKExp::TRP_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(16.5f, 45.5f)), module, EuroTRKExp::FILL_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(44.5f, 45.5f)), module, EuroTRKExp::SCENE_INPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(16.5f, 64.5f)), module, EuroTRKExp::CLK1_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(44.5f, 64.5f)), module, EuroTRKExp::CLK2_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(16.5f, 75.5f)), module, EuroTRKExp::CLK4_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(44.5f, 75.5f)), module, EuroTRKExp::CLK8_OUTPUT));
        for (int i = 0; i < 8; i++)
            addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(11.0f + (i % 4) * 13.0f, (i < 4) ? 95.5f : 112.5f)), module, EuroTRKExp::ACC_OUTPUT + i));
    }
};
Model* modelEuroTRKExp = createModel<EuroTRKExp, EuroTRKExpWidget>("EuroTRKExp");
