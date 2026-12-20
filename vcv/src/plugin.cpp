#include "plugin.hpp"
Plugin* pluginInstance;
void init(Plugin* p) {
    pluginInstance = p;
    p->addModel(modelEuroTRK16);
    p->addModel(modelSwissArmySynth);
    p->addModel(modelEuroKick80);
    p->addModel(modelEuroSnare80);
    p->addModel(modelEuroHat80);
}
