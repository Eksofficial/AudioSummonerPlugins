// Forged: the plugin-side Dsp (MIDI pads, window edits, the pads saved and restored) on a 7.1 track.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Forged/Source plugins/instruments/Forged/tests/dsp_test.cpp
#include <cstdio>
#include <cmath>
#include <xmmintrin.h>
#include "ForgedDsp.h"
int main(){
  _mm_setcsr(_mm_getcsr()|0x8040);
  static fgd::Dsp d; d.prepare(48000); float v[fgd::kNumParams]; for(int i=0;i<fgd::kNumParams;++i) v[i]=fgd::kParams[i].def;
  d.setOutput(sk::OutMode::surround71,0.5); d.setParams(v); d.regenerate(7);
  d.midiEvent(1,1,36+11,110); d.event(fgd::Dsp::evSet,3,fgd::Dsp::fOn,1);
  double out[8], pk[8]={0}; bool ok=true;
  for(int i=0;i<48000*3;++i){ d.process(0,0,out); for(int c=0;c<8;++c){ if(!std::isfinite(out[c])) ok=false; pk[c]=std::max(pk[c],std::fabs(out[c])); } }
  for(int c=0;c<8;++c) printf("%.3f ",pk[c]); printf("\n");
  std::string s=d.saveExtra(); printf("extra %zu bytes ok=%d lat=%d\n", s.size(), ok, d.getLatencySamples());
  d.event(fgd::Dsp::evSet,0,fgd::Dsp::fKnob0+0,0.1f); std::string s2=d.saveExtra(); printf("edit changes text: %d\n", s!=s2);
  printf("load %d\n", d.loadExtra(s)); d.setParams(v); printf("restored: %d\n", d.saveExtra()==s);
  fgd::Dsp::View vw; d.fillView(vw); printf("rev %u pad0 %s n=%d\n", vw.bankRev, vw.bank.pads[0].name, vw.bank.pads[0].n);
}
