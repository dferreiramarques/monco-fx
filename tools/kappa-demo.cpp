// Renders: dry loop, then Kappa clean / crunch / OD (all with the provisional cab sim)
#include "../plugins/Kappa60/KappaDSP.hpp"
#include <cstdio>
#include <vector>
using namespace kappa;
static std::vector<float> readWav(const char* fn){ FILE* f=fopen(fn,"rb"); std::vector<float> d; if(!f) return d;
  fseek(f,44,SEEK_SET); int16_t s; while(fread(&s,2,1,f)==1) d.push_back(s/32768.f); fclose(f); return d; }
static void wav(const char* fn, const std::vector<float>& d, int sr){
  FILE* f=fopen(fn,"wb"); uint32_t n=d.size()*2, t;
  fwrite("RIFF",1,4,f); t=36+n; fwrite(&t,4,1,f); fwrite("WAVEfmt ",1,8,f);
  t=16; fwrite(&t,4,1,f); uint16_t s=1; fwrite(&s,2,1,f); fwrite(&s,2,1,f);
  t=sr; fwrite(&t,4,1,f); t=sr*2; fwrite(&t,4,1,f); s=2; fwrite(&s,2,1,f); s=16; fwrite(&s,2,1,f);
  fwrite("data",1,4,f); fwrite(&n,4,1,f);
  for(float v:d){ int16_t q=(int16_t)(fmax(-1,fmin(1,v))*32767); fwrite(&q,2,1,f);} fclose(f);}
int main(int argc,char**argv){
  const int sr=48000; auto in=readWav(argv[1]); in.resize(in.size()/2);
  struct S{const char* n; float od,odg,gain,lo,lm,hm,hi,flt,vol;} sets[]={
    {"clean, gain 5",          0,0, 5, 0,0,0,0, 1,5},
    {"crunch, gain 10, EQ",     0,0,10, 2,-2,3,1, 1,4},
    {"OD on, od 7, low cut",    1,7, 6, 0,-3,4,2, 2,5},
  };
  std::vector<float> out(in), gap(sr/2,0.f);
  for(auto& s:sets){ float p[kParamCount]={0}; p[kHiZ]=1;p[kOD]=s.od;p[kODGain]=s.odg;p[kGain]=s.gain;p[kLow]=s.lo;p[kLoMid]=s.lm;p[kHiMid]=s.hm;p[kHigh]=s.hi;p[kFilter]=s.flt;p[kVolume]=s.vol;p[kCab]=1;p[kPower]=1;
    Amp a; a.setSampleRate(sr); a.setParams(p); a.reset(); out.insert(out.end(),gap.begin(),gap.end());
    std::vector<float> y; double r=0,pk=0; for(float v:in){ float o=a.process(v); y.push_back(o); r+=o*o; pk=fmax(pk,fabs(o)); }
    double g = 0.054/sqrt(r/in.size());  // level-match sections to the dry loop for listening
    printf("%-26s rms %.3f peak %.2f -> demo gain %+.1f dB\n", s.n, sqrt(r/in.size()), pk, 20*log10(g));
    for(float o:y) out.push_back(o*g); }
  wav(argv[2],out,sr);
}
