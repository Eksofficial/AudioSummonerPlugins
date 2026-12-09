// the AUTO rules of the Warden window, on synthetic speech: bursts of a buzzy voice over a noise floor, with s bursts (high noise) in some words
#include "WardenDsp.h"
#include <cstdio>
#include <random>
#include <algorithm>
using namespace wdn;
static float pct (std::vector<float> h, float q) { std::sort (h.begin(), h.end()); return h[(size_t) std::lround (q * (h.size() - 1))]; }
int main(){
 const double sr=48000;
 for (double floorDb : { -70.0, -55.0, -45.0 }) for (double voiceDb : { -24.0, -12.0 }) {
  std::mt19937 rg(3); std::normal_distribution<double> nd;
  double hp=0, prevN=0;
  auto sig=[&](long i, bool& inWord, bool& inS){ double t=std::fmod(i/sr,0.7); inWord=t<0.4; inS=inWord&&t>0.28&&((i/(long)(0.7*sr))%2==0);
    double n=nd(rg); double hn=n-prevN; prevN=n; hp=hn;
    double v=inWord? std::pow(10,voiceDb/20)*(0.6*std::sin(2*M_PI*140*i/sr)+0.3*std::sin(2*M_PI*280*i/sr)+0.15*std::sin(2*M_PI*2200*i/sr)) :0;
    double s=inS? std::pow(10,(voiceDb-4)/20)*hp*0.7 :0; return v+s+std::pow(10,floorDb/20)*n*0.3; };
  float v[kNumParams]; for(int k=0;k<kNumParams;++k) v[k]=kParams[k].def; v[pGMode]=1; v[pDMode]=1;
  Dsp d; d.prepare(sr); d.setParams(v); double out[8]; Dsp::View vw{}; std::vector<float> g, de; bool w,s;
  for(long i=0;i<(long)(8*sr);++i){ double x=sig(i,w,s); d.process(x,x,out); if(i%1600==0){ d.fillView(vw); if(vw.gateLevelDb>-100) g.push_back(vw.gateLevelDb); if(vw.deLevelDb>-100) de.push_back(vw.deLevelDb);} }
  const float lo=pct(g,0.1f), hi=pct(g,0.9f); float gthr=std::clamp(std::max(lo+6.0f, lo+0.35f*(hi-lo)),-90.0f,0.0f);
  const float med=pct(de,0.5f), top=pct(de,0.95f); float dthr=std::clamp(std::max(med+3.0f, top-6.0f),-60.0f,0.0f);
  v[pGThr]=gthr; v[pDThr]=dthr; d.setParams(v);
  long openWord=0, words=0, openGap=0, gaps=0; double grS=0, grBody=0; long nS=0, nB=0;
  for(long i=0;i<(long)(8*sr);++i){ double x=sig(i,w,s); d.process(x,x,out); if(i%480==0){ d.fillView(vw); double t=std::fmod(i/sr,0.7);
    if(w&&t>0.05&&t<0.35){ ++words; if(vw.gateOpen>0) ++openWord; } if(!w&&t>0.5){ ++gaps; if(vw.gateOpen>0) ++openGap; }
    if(s){ grS+=vw.deGr; ++nS;} else if(w&&t>0.05&&t<0.25){ grBody+=vw.deGr; ++nB;} } }
  std::printf("floor %4.0f voice %4.0f: gate thr %6.1f (open in words %3.0f%%, in gaps %3.0f%%)  de thr %6.1f (s: %.1f dB off, voice: %.1f dB off)\n",
    floorDb,voiceDb,gthr,100.0*openWord/words,100.0*openGap/gaps,dthr,grS/std::max(1L,nS),grBody/std::max(1L,nB)); }
}
