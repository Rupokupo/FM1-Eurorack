#pragma once
#include <rack.hpp>
using namespace rack;
extern Plugin* pluginInstance;
extern Model* modelEuroTRK16;
extern Model* modelEuroTRKExp;

struct EuroTRKExpMsg {
    bool linked = false;
    bool playing = false;
    bool masterClk = false;
    uint8_t accentMask = 0u; /* bit 0..7 = T01..T08 accent pulse */
    bool patConnected = false;
    uint8_t patSelect = 0u;
    bool trpConnected = false;
    int8_t transposeSt = 0;
    bool fillActive = false;
    bool sceneConnected = false;
    uint8_t sceneSelect = 0u;
};
