#include "tracker.h"
#include "plugin.hpp"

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
        configOutput(CLK1_OUTPUT, "Master Clock /1");
        configOutput(CLK2_OUTPUT, "Master Clock /2");
        configOutput(CLK4_OUTPUT, "Master Clock /4");
        configOutput(CLK8_OUTPUT, "Master Clock /8");
        for (int i = 0; i < 8; i++)
            configOutput(ACC_OUTPUT + i, string::f("Track %d Accent Trigger", i + 1));

        leftExpander.producerMessage = &leftMsg[0]; leftExpander.consumerMessage = &leftMsg[1];
        rightExpander.producerMessage = &rightMsg[0]; rightExpander.consumerMessage = &rightMsg[1];
    }

    void process(const ProcessArgs& args) override {
        EuroTRKExpMsg* inMsg = nullptr;
        if (leftExpander.module && leftExpander.module->model == modelEuroTRK16 && leftExpander.consumerMessage)
            inMsg = (EuroTRKExpMsg*)leftExpander.consumerMessage;
        else if (rightExpander.module && rightExpander.module->model == modelEuroTRK16 && rightExpander.consumerMessage)
            inMsg = (EuroTRKExpMsg*)rightExpander.consumerMessage;

        bool linked = (inMsg && inMsg->linked);
        lights[LINK_LIGHT].setBrightness(linked ? 1.f : 0.f);

        if (linked) {
            if (inMsg->playing && !prevPlaying) clkCount = 0u;
            prevPlaying = inMsg->playing;
            if (inMsg->masterClk) {
                clkPulses[0].trigger(0.002f);
                if ((clkCount % 2u) == 0u) clkPulses[1].trigger(0.002f);
                if ((clkCount % 4u) == 0u) clkPulses[2].trigger(0.002f);
                if ((clkCount % 8u) == 0u) clkPulses[3].trigger(0.002f);
                clkCount++;
            }
            for (int i = 0; i < 8; i++)
                if ((inMsg->accentMask >> i) & 1u) accPulses[i].trigger(0.002f);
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
        if (leftExpander.module && leftExpander.module->model == modelEuroTRK16 && leftExpander.producerMessage) { fillOut((EuroTRKExpMsg*)leftExpander.producerMessage); leftExpander.messageFlipRequested = true; }
        if (rightExpander.module && rightExpander.module->model == modelEuroTRK16 && rightExpander.producerMessage) { fillOut((EuroTRKExpMsg*)rightExpander.producerMessage); rightExpander.messageFlipRequested = true; }
    }
};

struct EuroTRKExpWidget : ModuleWidget {
    EuroTRKExpWidget(EuroTRKExp* module) {
        setModule(module);
        setPanel(createPanel(asset::plugin(pluginInstance, "res/EuroTRKExp.svg")));
        addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, 0)));
        addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
        addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
        addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
        addChild(createLightCentered<SmallLight<GreenLight>>(mm2px(Vec(32.5f, 17.5f)), module, EuroTRKExp::LINK_LIGHT));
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
