#include <cstdlib>
#include <ctime>
#include "../../plugins/GreenRinger/GreenRingerDSP.hpp"
#include <cstdio>
#include <vector>
#include <cstdint>
static void wav(const char* fn, const std::vector<float>& d, int sr){
  FILE* f=fopen(fn,"wb"); uint32_t n=d.size()*2, t;
  fwrite("RIFF",1,4,f); t=36+n; fwrite(&t,4,1,f); fwrite("WAVEfmt ",1,8,f);
  t=16; fwrite(&t,4,1,f); uint16_t s=1; fwrite(&s,2,1,f); fwrite(&s,2,1,f);
  t=sr; fwrite(&t,4,1,f); t=sr*2; fwrite(&t,4,1,f); s=2; fwrite(&s,2,1,f); s=16; fwrite(&s,2,1,f);
  fwrite("data",1,4,f); fwrite(&n,4,1,f);
  for(float v:d){ int16_t q=(int16_t)(fmax(-1,fmin(1,v))*32767); fwrite(&q,2,1,f);} fclose(f);}
int main(){
  const int sr=48000; gr::GreenRinger g; g.setSampleRate(sr); g.diode=getenv("GE")?1:0;
  // sine 220 Hz, 0.3 amplitude -> measure harmonics
  std::vector<float> y(sr);
  for(int i=0;i<sr;i++) y[i]=g.process(0.3f*sin(2*M_PI*220*i/sr));
  auto mag=[&](double f){double re=0,im=0;for(int i=sr/2;i<sr;i++){re+=y[i]*cos(2*M_PI*f*i/sr);im+=y[i]*sin(2*M_PI*f*i/sr);}return 2*sqrt(re*re+im*im)/(sr/2);};
  printf("Si: 220=%.4f 440=%.4f 660=%.4f 880=%.4f\n",mag(220),mag(440),mag(660),mag(880));
  double rms=0; for(int i=sr/2;i<sr;i++) rms+=y[i]*y[i]; printf("rms out %.3f (in %.3f)\n",sqrt(rms/(sr/2)),0.3/sqrt(2));
  // plucked saw notes demo, dry then wet
  std::vector<float> in, out; double ph=0; double notes[]={110,146.8,196,246.9,329.6,220};
  for(double f:notes) for(int i=0;i<sr;i++){ph+=f/sr; ph-=floor(ph); in.push_back(0.5*exp(-3.0*i/sr)*(2*ph-1)*0.8);}
  gr::GreenRinger h; h.setSampleRate(sr);
  for(float v:in) out.push_back(v); for(float v:in) out.push_back(h.process(v));
  wav("demo.wav",out,sr);
  // speed
  std::vector<float> big(sr*10, 0.2f); clock_t t0=clock(); float s=0; for(float v:big) s+=h.process(v);
  printf("10s audio in %.3f s cpu (%f)\n",(double)(clock()-t0)/CLOCKS_PER_SEC,s);
}
