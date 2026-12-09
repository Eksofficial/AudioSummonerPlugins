// Auto Sensitivity (1.5.0): synthetic hits every 0.5 s over a noise bed; the answer must catch all 16 hits in the next 8 s, or refuse when the hits sit under the bed.
#include "ThudDsp.h"
#include <cstdio>
#include <random>
using namespace thd;
// hits (decaying 60 Hz + noise bursts) every 0.5 s over a steady noise bed at bedDb; returns the auto sens and how many hits are then detected in 8 s
int main(){
  const double sr=48000;
  for (double bedDb : { -60.0, -36.0, -24.0, -18.0 }) for (double hitDb : { -20.0, -6.0 }) {
    Dsp d; d.prepare(sr); float v[kNumParams]; for(int i=0;i<kNumParams;++i) v[i]=kParams[i].def; d.setParams(v);
    std::mt19937 rg(1); std::normal_distribution<double> nd;
    auto sig=[&](long i){ double t=std::fmod(i/sr,0.5); double bed=std::pow(10,bedDb/20)*nd(rg)*0.5; double h=std::pow(10,hitDb/20)*std::exp(-t*30)*(std::sin(2*M_PI*60*t)+0.6*nd(rg)*std::exp(-t*200)); return bed+h; };
    double out[8]; Dsp::View vw{};
    d.command(Dsp::cmdAutoSens);
    long i=0; for(;i<(long)(9*sr);++i){ double x=sig(i); d.process(x,x,out);} d.fillView(vw);
    float as=vw.autoSens; unsigned h0=vw.hits;
    if(as>=0){ v[pSens]=as; d.setParams(v);} 
    for(long k=0;k<(long)(8*sr);++k,++i){ double x=sig(i); d.process(x,x,out);} d.fillView(vw);
    std::printf("bed %5.0f dB hit %4.0f dB: auto sens %6.1f, hits in next 8 s %u (16 real)\n",bedDb,hitDb,as,vw.hits-h0);
  }
}
