// Offline test: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips2/Farcall/Source plugins/cantrips2/Farcall/tests/t_fcl.cpp
#include <memory>
#include "FarcallDsp.h"
#include <cstdio>
#include <vector>
int main(){
  int bad=0; const double sr=48000; 
  for(int pi=0;pi<(int)fcl::presets().size()+7;++pi){
    auto d=std::make_unique<fcl::Dsp>(); d->prepare(sr); d->setOutput(sk::OutMode::stereo,0);
    std::vector<float> p(fcl::kNumParams); for(int i=0;i<fcl::kNumParams;++i)p[i]=fcl::kParams[i].def;
    if(pi<(int)fcl::presets().size()) for(auto&kv:fcl::presets()[pi].values)p[kv.first]=kv.second;
    else { int k=pi-fcl::presets().size(); static const float dist[]={2,25,100,25,25,15,30}; p[fcl::pDistance]=dist[k]; p[fcl::pBarrier]= k==3?1:k==4?2:k==5?3:0; }
    d->setParams(p.data());
    // noise burst sound into memory
    auto&a=d->memAudio(); auto&m=d->memMeta(); sk::Rng r; r.seed(5);
    int len=24000; for(int i=0;i<len;++i) a[i]=(float)(r.bip()*0.5*std::exp(-i/6000.0)*(0.5+0.5*std::sin(i*0.05)));
    m[0]=len;m[1]=0.5;m[2]=1; d->memorySwapped(); d->command(fcl::cmdPlay);
    double o[8]; double rms=0,pk=0; bool nan=false; int n=0; int lat=d->getLatencySamples();
    for(int i=0;i<(int)(12*sr);++i){ d->process(0,0,o); if(i<lat)continue; if(!std::isfinite(o[0])||!std::isfinite(o[1])) nan=true; rms+=o[0]*o[0]+o[1]*o[1]; pk=std::max(pk,std::max(std::abs(o[0]),std::abs(o[1]))); ++n; if(d->finished()&&i>lat+64)break;}
    printf("%2d len=%.2fs rms=%.4f pk=%.3f %s\n",pi,n/sr,std::sqrt(rms/n/2),pk,nan?"NAN":"ok"); if(nan)++bad;
  }
  printf(bad?"FAIL\n":"all ok\n"); return bad;
}
