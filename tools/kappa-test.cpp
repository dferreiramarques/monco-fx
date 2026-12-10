#include "../plugins/Kappa60/KappaDSP.hpp"
#include <cstdio>
#include <vector>
using namespace kappa;
static void thd(float* p, double amp, const char* name){
  const int sr=48000; Amp a; a.setSampleRate(sr); a.setParams(p); a.reset(); std::vector<double> y(sr);
  for(int i=0;i<sr;i++) y[i]=a.process((float)(amp*sin(2*M_PI*220*i/sr)));
  auto mag=[&](double h){double re=0,im=0;for(int i=sr/2;i<sr;i++){re+=y[i]*cos(2*M_PI*h*i/sr);im+=y[i]*sin(2*M_PI*h*i/sr);}return 2*sqrt(re*re+im*im)/(sr/2);};
  double f1=mag(220),hs=0; for(int k=2;k<=10;k++){double m=mag(220*k);hs+=m*m;}
  double pk=0; for(int i=sr/2;i<sr;i++) pk=fmax(pk,fabs(y[i]));
  printf("%-34s out %.3f (%+.1f dB) peak %.2f  H2 %.0f H3 %.0f dB  THD %.1f%%  meter %.2f\n",name,f1,20*log10(f1/amp),pk,20*log10(mag(440)/f1),20*log10(mag(660)/f1),100*sqrt(hs)/f1,a.meter());
}
int main(){
  float p[kParamCount]={0}; p[kHiZ]=1;p[kODGain]=5;p[kGain]=5;p[kFilter]=kFilterOff;p[kVolume]=5;p[kCab]=0;p[kPower]=1;
  float in=0.3;
  for(float g: {2.f,5.f,7.f,10.f}){ p[kGain]=g; char n[64]; snprintf(n,64,"clean gain %.0f",g); thd(p,in,n); }
  p[kOD]=1; for(float o: {0.f,5.f,10.f}){ p[kGain]=5; p[kODGain]=o; char n[64]; snprintf(n,64,"OD on, odgain %.0f",o); thd(p,in,n); }
  p[kOD]=0; p[kGain]=5; p[kHiZ]=0; thd(p,in,"line mode, gain 5");
}
