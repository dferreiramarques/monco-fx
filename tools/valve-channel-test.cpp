#include "../plugins/ValveChannel/ValveChannelDSP.hpp"
#include <cstdio>
#include <vector>
using namespace vc;
static double thd(ChannelStrip& c, double amp, double f=1000, int sr=48000){
  std::vector<double> y(sr); for(int i=0;i<sr;i++) y[i]=c.process((float)(amp*sin(2*M_PI*f*i/sr)));
  auto mag=[&](double h){double re=0,im=0;for(int i=sr/2;i<sr;i++){re+=y[i]*cos(2*M_PI*h*i/sr);im+=y[i]*sin(2*M_PI*h*i/sr);}return 2*sqrt(re*re+im*im)/(sr/2);};
  double f1=mag(f), hs=0; for(int k=2;k<=8;k++){double m=mag(k*f); hs+=m*m;}
  printf("   fund %.3f (%.1f dB gain)  H2 %.1f dB  H3 %.1f dB  THD %.2f%%\n", f1, 20*log10(f1/amp), 20*log10(mag(2*f)/f1), 20*log10(mag(3*f)/f1), 100*sqrt(hs)/f1);
  return f1;
}
int main(){
  float p[kParamCount]={0}; p[kGain]=kGainDefault; p[kMicZ]=1; p[kEqIn]=1; p[kFader]=0; p[kOutput]=0; p[kPower]=1; p[kMidFreq]=2; p[kHpf]=0;
  int pos[]={0,4,6,7,13,16,19};
  for(int g:pos){ p[kGain]=g; ChannelStrip c; c.setSampleRate(48000); c.setParams(p); printf("%s %+.0f, input 0.5 FS:\n", gainIsMic(g)?"MIC":"LINE", gainDb(g)); thd(c,0.5); }
  // EQ response check
  p[kGain]=kGainDefault; p[kEqIn]=1;
  struct {int prm; float v; const char* n;} t[]={{kHfGain,16,"HF +16"},{kMidGain,18,"MID 1.6k +18"},{kLowGain,16,"LOW 110 +16"},{kHpf,3,"HPF 160"}};
  for(auto& e:t){ float q[kParamCount]; for(int i=0;i<kParamCount;i++) q[i]=p[i]; q[e.prm]=e.v; if(e.prm==kLowGain) q[kLowFreq]=3;
    printf("%s:", e.n); double fr[]={40,110,160,400,1600,5000,12000,16000};
    for(double f:fr){ ChannelStrip c; c.setSampleRate(48000); c.setParams(q); int sr=48000; std::vector<double> y(sr/2); double re=0,im=0;
      for(int i=0;i<sr/2;i++){double s=c.process((float)(0.01*sin(2*M_PI*f*i/sr))); if(i>sr/4){re+=s*cos(2*M_PI*f*i/sr);im+=s*sin(2*M_PI*f*i/sr);}}
      printf(" %g:%+.1f", f, 20*log10(2*sqrt(re*re+im*im)/(sr/4)/0.01)); }
    printf("\n"); }
}
