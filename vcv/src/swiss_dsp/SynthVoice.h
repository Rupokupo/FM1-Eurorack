#pragma once
#include "ControlState.h"
namespace swiss {
struct AudioFrame {
    float vco_out = 0.0f;
    float filter_out = 0.0f;
    float main_out = 0.0f;
    float env_out = 0.0f;
};
class SynthVoice {
public:
    virtual ~SynthVoice() = default;
    virtual void Init(float sample_rate) = 0;
    virtual const char* GetName() const = 0;
    virtual int GetId() const = 0;
    virtual AudioFrame Process(const ControlState& ctrl, float ext_filt_in, float ext_vca_in) = 0;
};
}

namespace swiss {
static inline float se_tanh(float x) { if (x > 3.0f) return 1.0f; if (x < -3.0f) return -1.0f; float x2 = x * x; return x * (27.0f + x2) / (27.0f + 9.0f * x2); }
}
