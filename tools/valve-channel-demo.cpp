// Renders a demo: dry loop, then Valve Channel at different settings.
#include "../plugins/ValveChannel/ValveChannelDSP.hpp"
#include <cstdio>
#include <vector>
using namespace vc;
static std::vector<float> readWav(const char* fn){ FILE* f=fopen(fn,"rb"); std::vector<float> d; if(!f) return d;
  fseek(f,44,SEEK_SET); int16_t s; while(fread(&s,2,1,f)==1) d.push_back(s/32768.f); fclose(f); return d; }
static void wav(const char* fn, const std::vector<float>& d, int sr){
  FILE* f=fopen(fn,"wb"); uint32_t n=d.size()*2, t;
  fwrite("RIFF",1,4,f); t=36+n; fwrite(&t,4,1,f); fwrite("WAVEfmt ",1,8,f);
  t=16; fwrite(&t,4,1,f); uint16_t s=1; fwrite(&s,2,1,f); fwrite(&s,2,1,f);
  t=sr; fwrite(&t,4,1,f); t=sr*2; fwrite(&t,4,1,f); s=2; fwrite(&s,2,1,f); s=16; fwrite(&s,2,1,f);
  fwrite("data",1,4,f); fwrite(&n,4,1,f);
  for(float v:d){ int16_t q=(int16_t)(fmax(-1,fmin(1,v))*32767); fwrite(&q,2,1,f);} fclose(f);}
int main(int argc, char** argv){
  const int sr=48000; auto in=readWav(argv[1]); if(in.empty()){printf("no input\n");return 1;}
  in.resize(in.size()/2);  // one loop pass (10 s)
  float base[kParamCount]={0}; base[kGain]=kGainDefault; base[kMicZ]=1; base[kEqIn]=1; base[kMidFreq]=2; base[kPower]=1;
  struct S{const char* name; int gain; float out; float hf, midf, mid, lowf, low, hpf;} sets[]={
    {"LINE 0, EQ plano",          4,   0, 0,2,0,0,0,0},
    {"MIC 70, EQ brilho+corpo",  17, -20, 5,3,4,3,3,2},
    {"MIC 80, saturado, HPF 160",19, -24, 2,2,-3,0,0,3},
  };
  std::vector<float> out(in), gap(sr/2,0.f);
  for(auto& s:sets){ float p[kParamCount]; for(int i=0;i<kParamCount;i++) p[i]=base[i];
    p[kGain]=s.gain; p[kOutput]=s.out; p[kHfGain]=s.hf; p[kMidFreq]=s.midf; p[kMidGain]=s.mid; p[kLowFreq]=s.lowf; p[kLowGain]=s.low; p[kHpf]=s.hpf;
    p[kFader] = s.gain==19 ? -2.f : 0.f;
    ChannelStrip c; c.setSampleRate(sr); c.setParams(p); c.reset();
    out.insert(out.end(),gap.begin(),gap.end()); double pk=0,r=0;
    for(float v:in){ float y=c.process(v); pk=fmax(pk,fabs(y)); r+=y*y; out.push_back(y); }
    printf("%-28s peak %.2f rms %.3f\n", s.name, pk, sqrt(r/in.size())); }
  wav(argv[2],out,sr);
}
