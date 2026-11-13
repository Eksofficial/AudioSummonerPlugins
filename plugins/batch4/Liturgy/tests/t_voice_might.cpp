#include <cstdio>
#include <memory>
#include "LiturgyDsp.h"
using namespace ltg;
int main(){
  const double SR=48000; const int N=SR*4;
  const auto& ps=presets(); int bad=0;
  for(size_t k=0;k<ps.size();++k) for(int src=0;src<2;++src){
    std::vector<float> v(kNumParams); for(int i=0;i<kNumParams;++i) v[i]=kParams[i].def;
    for(auto&o:ps[k].values) v[o.first]=o.second;
    auto d=std::make_unique<Dsp>(); d->prepare(SR); d->regenerate(5); d->setParams(v.data());
    double ph=0,o[8],pk=0,s=0,si=0; sk::Rng r; r.seed(2);
    for(int i=0;i<N;++i){double t=i/SR; double f0=src?260:110; ph+=f0/SR; ph-=floor(ph);
      double sg=0; for(int q=1;q<25;++q) sg+=sin(6.2832*ph*q)/q; double env=fmod(t,0.3)<0.2?1:0; double x=0.25*env*sg + (src? 0:0);
      d->process(x,x,o); if(!std::isfinite(o[0])||!std::isfinite(o[1])) bad++; pk=std::max(pk,fabs(o[0])); if(i>SR){s+=o[0]*o[0]; si+=x*x;}}
    if(k>=16) printf("%-20s src%d peak %.2f rms out/in %.2f dB\n",ps[k].name,src,pk,10*log10(s/(si+1e-12)));
  }
  printf("NaN count %d\n",bad);
  // voice types swap live without blowups
  std::vector<float> v(kNumParams); for(int i=0;i<kNumParams;++i) v[i]=kParams[i].def;
  auto d=std::make_unique<Dsp>(); d->prepare(SR); d->setParams(v.data()); double o[8]; int nb=0; double ph=0;
  for(int i=0;i<SR*5;++i){ if(i%24000==0){v[pVoice]=(i/24000)%5; v[pMight]=(i/24000)%2*100; d->setParams(v.data());}
    ph+=150/SR; ph-=floor(ph); double x=0.3*sin(6.2832*ph)*(fmod(i/SR,.3)<.2); d->process(x,x,o); if(!std::isfinite(o[0])||fabs(o[0])>2) nb++; }
  printf("live switch bad %d\n",nb);
}
