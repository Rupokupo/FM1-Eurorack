#pragma once
namespace swiss {
class DCBlocker {
public:
    void Init(float sr = 48000.0f) {
        r_ = 1.0f - (31.4159f / sr); // ~5 Hz cutoff
        x1_ = 0.0f; y1_ = 0.0f;
    }
    float Process(float x) {
        float y = x - x1_ + r_ * y1_;
        x1_ = x; y1_ = y;
        return y;
    }
private:
    float r_ = 0.9993f, x1_ = 0.0f, y1_ = 0.0f;
};
}
