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
  for(int i=0;i<len;i++){ double t=(double)i/sr;
    double f=445+15*sin(2*M_PI*0.5*t - M_PI/2) ; // 430..460 Hz, starts at 430
    ph+=2*M_PI*f/sr; if(ph>2*M_PI) ph-=2*M_PI;
    double a=0.3; if(t<0.01) a*=t/0.01; if(t>6) a*=exp(-(t-6)*1.5); if(t>9.95) a*=(10-t)/0.05;
    x[i]=(float)(a*sin(ph)); }
  std::vector<float> out(x), gap(sr/2,0.f);
  for(int d=0;d<2;d++){ gr::GreenRinger g; g.setSampleRate(sr); g.diode=d; out.insert(out.end(),gap.begin(),gap.end());
    for(float v:x) out.push_back(0.95f*tanhf(g.process(v)/0.95f)); }
  wav("Green Ringer teste sinusoide 430-460 Hz.wav",out,sr);
  // check dominant freq in wet Si around t=2s (window 0.1 s)
  for(int d=0;d<2;d++){ int off=(int)((10.5+d*10.5+3.0)*sr); double best=0,bf=0;
    for(double f=200;f<2000;f+=2){double re=0,im=0;for(int i=0;i<4800;i++){re+=out[off+i]*cos(2*M_PI*f*i/sr);im+=out[off+i]*sin(2*M_PI*f*i/sr);}double m=re*re+im*im;if(m>best){best=m;bf=f;}}
    printf("diode %d dominant ~%.0f Hz at t=3s (input ~445 Hz)\n",d,bf); }
}
