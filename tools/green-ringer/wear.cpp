#include "../../plugins/GreenRinger/GreenRingerDSP.hpp"
#include <cstdio>
#include <cstdint>
#include <vector>
static void wav(const char* fn, const std::vector<float>& d, int sr){
  FILE* f=fopen(fn,"wb"); uint32_t n=d.size()*2, t;
  fwrite("RIFF",1,4,f); t=36+n; fwrite(&t,4,1,f); fwrite("WAVEfmt ",1,8,f);
  t=16; fwrite(&t,4,1,f); uint16_t s=1; fwrite(&s,2,1,f); fwrite(&s,2,1,f);
  t=sr; fwrite(&t,4,1,f); t=sr*2; fwrite(&t,4,1,f); s=2; fwrite(&s,2,1,f); s=16; fwrite(&s,2,1,f);
  fwrite("data",1,4,f); fwrite(&n,4,1,f);
  for(float v:d){ int16_t q=(int16_t)(fmax(-1,fmin(1,v))*32767); fwrite(&q,2,1,f);} fclose(f);}
int main(){
  const int sr=48000, len=10*sr;
  std::vector<float> x(len); double ph=0;
  for(int i=0;i<len;i++){ double t=(double)i/sr; double f=445+15*sin(2*M_PI*0.5*t - M_PI/2);
    ph+=2*M_PI*f/sr; if(ph>2*M_PI) ph-=2*M_PI;
    double a=0.3; if(t<0.01) a*=t/0.01; if(t>6) a*=exp(-(t-6)*1.5); if(t>9.95) a*=(10-t)/0.05;
    x[i]=(float)(a*sin(ph)); }
  std::vector<float> out(x), gap(sr/2,0.f);
  double wears[]={0,0.5,1.0};
  for(double w:wears){ gr::GreenRinger g; g.setSampleRate(sr); g.wear=w; out.insert(out.end(),gap.begin(),gap.end());
    std::vector<float> y; for(float v:x) y.push_back(0.95f*tanhf(g.process(v)/0.95f));
    // stats over 1..6 s in 0.5 s windows: level of fundamental (~input f) vs octave, rms variation
    double mn=1e9,mx=0; double fundSum=0,octSum=0;
    for(int wdw=2;wdw<12;wdw++){ int o=wdw*sr/2, n=sr/2; double r=0; for(int i=0;i<n;i++) r+=y[o+i]*y[o+i]; r=sqrt(r/n); mn=fmin(mn,r); mx=fmax(mx,r);
      // demodulate with input phase
      double re1=0,im1=0,re2=0,im2=0, p=0; // recompute input phase
      }
    out.insert(out.end(),y.begin(),y.end());
    // spectral: average magnitude in 420-470 band vs 850-930 band over 1-6 s
    auto band=[&](double f0,double f1){double s=0;int c=0;for(double f=f0;f<=f1;f+=5){double re=0,im=0;for(int i=sr;i<6*sr;i++){re+=y[i]*cos(2*M_PI*f*i/sr);im+=y[i]*sin(2*M_PI*f*i/sr);}s+=sqrt(re*re+im*im);c++;}return s/c;};
    printf("wear %3.0f%%: rms %.3f..%.3f  fund/oct ratio %.1f dB\n",w*100,mn,mx,20*log10(band(425,465)/band(855,925)));
  }
  wav("Green Ringer teste Wear 0-50-100.wav",out,sr);
}
