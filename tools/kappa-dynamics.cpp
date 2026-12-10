// Measures the Kappa preamp's dynamics: input/output level curve, and how the
// output settles after a loud note starts (bloom / sag): level at 3 ms vs 300 ms.
#include "../plugins/Kappa60/KappaDSP.hpp"
#include <cstdio>
#include <vector>
using namespace kappa;
static double rmsDb(const std::vector<float>& y, int a, int b){ double r=0; for(int i=a;i<b;i++) r+=y[i]*y[i]; return 10*log10(r/(b-a)+1e-20); }
static void run(const char* name, float gain, int od, float odg){
  const int sr=48000; float p[kParamCount]={0}; p[kHiZ]=1;p[kOD]=od;p[kODGain]=odg;p[kGain]=gain;p[kFilter]=kFilterOff;p[kVolume]=5;p[kCab]=0;p[kPower]=1;
  printf("%s\n  in dB :", name); for(int L=-30;L<=0;L+=6) printf(" %5d",L); printf("\n  out dB:");
  double first=0;
  for(int L=-30;L<=0;L+=6){ Amp a; a.setSampleRate(sr); a.setParams(p); a.reset(); std::vector<float> y(sr/2); double amp=pow(10,L/20.0);
    for(int i=0;i<sr/2;i++) y[i]=a.process((float)(amp*sin(2*M_PI*196*i/sr)));
    double o=rmsDb(y,sr/4,sr/2); if(L==-30) first=o; printf(" %5.1f",o-first-(-30)); }
  // bloom: loud burst, compare 2-12 ms window with 290-300 ms window
  Amp a; a.setSampleRate(sr); a.setParams(p); a.reset(); std::vector<float> y(sr/2);
  for(int i=0;i<sr/2;i++) y[i]=a.process((float)(0.7*sin(2*M_PI*196*i/sr)));
  printf("\n  burst 0.7: %+.1f dB from attack (2-12 ms) to sustain (290-300 ms)\n", rmsDb(y,sr*290/1000,sr*300/1000)-rmsDb(y,sr*2/1000,sr*12/1000));
}
int main(){ run("clean gain 5",5,0,0); run("clean gain 10",10,0,0); run("OD gain 8",6,1,8); }
