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
