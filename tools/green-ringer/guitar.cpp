#include "../../plugins/GreenRinger/GreenRingerDSP.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <vector>
static void wav(const char* fn, const std::vector<float>& d, int sr){
  FILE* f=fopen(fn,"wb"); uint32_t n=d.size()*2, t;
  fwrite("RIFF",1,4,f); t=36+n; fwrite(&t,4,1,f); fwrite("WAVEfmt ",1,8,f);
  t=16; fwrite(&t,4,1,f); uint16_t s=1; fwrite(&s,2,1,f); fwrite(&s,2,1,f);
  t=sr; fwrite(&t,4,1,f); t=sr*2; fwrite(&t,4,1,f); s=2; fwrite(&s,2,1,f); s=16; fwrite(&s,2,1,f);
  fwrite("data",1,4,f); fwrite(&n,4,1,f);
  for(float v:d){ int16_t q=(int16_t)(fmax(-1,fmin(1,v))*32767); fwrite(&q,2,1,f);} fclose(f);}
static double midi(double m){return 440*pow(2,(m-69)/12);}
// event: beat start, length (beats), midi note, type: 0 pluck,1 legato(hammer/pull),2 bend from (note-2),3 slide from prev
struct Ev{double b,len,n;int type;double vib;};
int main(){
  const int sr=48000; const double bpm=96, spb=60.0/bpm;
  // A minor pentatonic lick, 12th position, 2 bars (8 beats)
  std::vector<Ev> lick={
    {0.0,0.5,76,0,0},{0.5,0.25,79,0,0},{0.75,0.25,81,1,0},{1.0,0.5,79,1,0},{1.5,0.5,76,0,0},
    {2.0,1.0,76,2,0.25},{3.0,0.5,74,0,0},{3.5,0.5,72,0,0},
    {4.0,0.25,69,0,0},{4.25,0.25,72,1,0},{4.5,0.5,74,0,0},{5.0,0.5,76,3,0},{5.5,0.5,79,0,0},
    {6.0,2.0,81,0,0.35}};
  const int loopLen=(int)(8*spb*sr);
  std::vector<float> loop(loopLen,0.f);
  const int N=4096; std::vector<double> buf(N,0); int w=0; double lp=0, freq=midi(76);
  srand(7);
  size_t ei=0; double bendFrom=0,bendT=0, slideFrom=0; int curType=0; double vibAmt=0, evStart=0;
  double hp1=0,hpx=0, lp1=0, lp2=0;
  for(int i=0;i<loopLen;i++){
    double t=(double)i/sr, beat=t/spb;
    if(ei<lick.size() && beat>=lick[ei].b){
      const Ev& e=lick[ei]; curType=e.type; vibAmt=e.vib; evStart=t;
      double target=midi(e.n);
      if(e.type==2){bendFrom=midi(e.n-2);}
      if(e.type==3){slideFrom=freq;}
      if(e.type==0||e.type==2){ // pluck: fill string with filtered noise, pick near bridge
        double f0 = e.type==2? bendFrom: target; int L=(int)(sr/f0);
        double s=0; for(int k=0;k<L;k++){double r=(rand()/(double)RAND_MAX*2-1); s=0.6*s+0.4*r; buf[(w-k+N)%N]+= 0.55*s;}
      } else if(e.type==1){ // legato: small excitation
        int L=(int)(sr/target); for(int k=0;k<L;k++){buf[(w-k+N)%N]*=1.0; buf[(w-k+N)%N]+=0.08*(rand()/(double)RAND_MAX*2-1);}
      }
      freq=target; ei++;
    }
    double f=freq, dt=t-evStart;
    if(curType==2){ double a=fmin(1.0,dt/0.12); f=bendFrom*pow(freq/bendFrom,a*a*(3-2*a)); }
    if(curType==3){ double a=fmin(1.0,dt/0.07); f=slideFrom*pow(freq/slideFrom,a); }
    if(vibAmt>0 && dt>0.25) f*=pow(2,(vibAmt*0.5*sin(2*M_PI*5.5*(dt-0.25)))/12.0);
    double L=sr/f; double rp=w-L; while(rp<0) rp+=N; int i0=(int)rp; double fr=rp-i0;
    double y=buf[i0%N]*(1-fr)+buf[(i0+1)%N]*fr;
    double nl=0.5*(y+lp); lp=y;           // loss filter
    buf[w]=nl*0.9965; w=(w+1)%N;
    // pickup / amp-less DI coloration: HP 80 Hz, resonant-ish LP ~3.5 kHz (two poles)
    double hy=0.995*(hp1+y-hpx); hpx=y; hp1=hy;
    double c=1-exp(-2*M_PI*3500.0/sr); lp1+=c*(hy-lp1); lp2+=c*(lp1-lp2);
    loop[i]=(float)(lp2*1.4);
  }
  double pk=0; for(float v:loop) pk=fmax(pk,fabs(v)); for(float& v:loop) v*=0.5/pk; // peak -6 dBFS
  std::vector<float> dry; for(int r=0;r<2;r++) dry.insert(dry.end(),loop.begin(),loop.end());
  wav("Loop guitarra solo seco.wav",dry,sr);
  std::vector<float> demo(dry);
  std::vector<float> gap(sr/2,0.f);
  for(int d=0;d<2;d++){ gr::GreenRinger g; g.setSampleRate(sr); g.diode=d; demo.insert(demo.end(),gap.begin(),gap.end());
    std::vector<float> wet; for(float v:dry) wet.push_back(g.process(v));
    double p=0; for(float v:wet) p=fmax(p,fabs(v)); double k=1.0; for(float& v:wet) v=0.95*tanh(v/0.95);
    printf("diode %d: level %.1f dB\n",d,20*log10(k));
    for(float v:wet) demo.push_back(v*k); }
  wav("Green Ringer demo guitarra.wav",demo,sr);
  printf("loop %.1fs, demo %.1fs\n",(double)dry.size()/sr,(double)demo.size()/sr);
}
