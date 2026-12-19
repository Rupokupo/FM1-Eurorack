#pragma once
#include <cstdint>
#include <vector>
#include <string>
#include <cmath>
namespace rack {
struct Vec { float x, y; Vec(float x=0, float y=0):x(x),y(y){} };
struct Box { Vec size{91.44f, 380.f}; };
struct Plugin { template<typename T> void addModel(T*){} };
struct Model {};
namespace asset { inline std::string plugin(Plugin*, const std::string& s){ return s; } }
constexpr float RACK_GRID_WIDTH = 15.f, RACK_GRID_HEIGHT = 380.f;
inline Vec mm2px(Vec v){ return v; }
struct Param { float v=0; float getValue()const{return v;} void setValue(float x){v=x;} };
struct Input { float v=0; bool conn=false; float getVoltage()const{return v;} bool isConnected()const{return conn;} };
struct Output { float v[16]={}; int ch=1; void setChannels(int c){ch=c;} void setVoltage(float x,int c=0){if(c>=0&&c<16)v[c]=x;} float getVoltage(int c=0)const{return v[c];} };
struct Light { float b=0; void setBrightness(float x){b=x;} };
struct Module {
    std::vector<Param> params; std::vector<Input> inputs; std::vector<Output> outputs; std::vector<Light> lights;
    struct ProcessArgs { float sampleRate=44100.f, sampleTime=1.f/44100.f; };
    void config(int np,int ni,int no,int nl){ params.resize(np); inputs.resize(ni); outputs.resize(no); lights.resize(nl); }
    void configButton(int,const char*){} void configParam(int,float,float,float def,const char*){}
    void configInput(int,const char*){} void configOutput(int,const char*){}
    virtual void process(const ProcessArgs&){} virtual ~Module()=default;
};
struct Widget { Box box; void addChild(Widget* w){delete w;} virtual ~Widget()=default; };
struct ModuleWidget : Widget { void setModule(Module*){} void setPanel(Widget* w){delete w;} void addParam(Widget* w){delete w;} void addInput(Widget* w){delete w;} void addOutput(Widget* w){delete w;} };
struct ScrewSilver : Widget {}; struct VCVButton : Widget {}; struct RoundBlackKnob : Widget {}; struct PJ301MPort : Widget {};
inline Widget* createPanel(const std::string&){ return new Widget(); }
template<typename T> T* createWidget(Vec){ return new T(); }
template<typename T> T* createParamCentered(Vec,Module*,int){ return new T(); }
template<typename T> T* createInputCentered(Vec,Module*,int){ return new T(); }
template<typename T> T* createOutputCentered(Vec,Module*,int){ return new T(); }
template<typename M, typename W> Model* createModel(const char*){ return new Model(); }
namespace dsp {
struct SchmittTrigger { bool st=false; bool process(float in){ bool hi=in>=1.f; bool tr=hi&&!st; st=hi; return tr; } };
struct PulseGenerator { float rem=0; void trigger(float d=1e-3f){rem=d;} bool process(float dt){ if(rem>0){rem-=dt;return true;} return false; } };
}
}
