// made-up sounds for the Biome tests (always the same). Not real recordings.
#pragma once
#include <vector>
#include <cmath>
#include <random>
#include <string>
using V = std::vector<float>; static const double SR = 48000;
struct Lp { double z=0,c; Lp(double hz):c(1-std::exp(-6.2831853*hz/SR)){} double operator()(double x){return z+=c*(x-z);} };
static V blank(double s){return V((size_t)(s*SR),0.f);}
static void hiss(V& a,double lvl,unsigned s){std::mt19937 g(s);std::normal_distribution<float>n;Lp l(3000);for(auto&x:a)x+=(float)(lvl*l(n(g)));}
static double hann(double u){return u<=0||u>=1?0:0.5-0.5*std::cos(6.2831853*u);}
static void chirp(V& a,double t,double d,double f0,double f1,double g){double ph=0;for(int i=0;i<(int)(d*SR);++i){double u=i/(d*SR);ph+=6.2831853*(f0+(f1-f0)*u)/SR;size_t k=(size_t)(t*SR)+i;if(k<a.size())a[k]+=(float)(g*std::pow(hann(u),0.5)*std::sin(ph));}}
static void thud(V& a,double t,double dec,double hz,double g,unsigned s){std::mt19937 r(s);std::normal_distribution<float>n;Lp l(hz);for(int i=0;i<(int)(dec*7*SR);++i){size_t k=(size_t)(t*SR)+i;if(k>=a.size())break;a[k]+=(float)(g*std::min(1.0,i/(0.001*SR))*std::exp(-i/(dec*SR))*l(n(r)));}}
// birds: phrases of 3-6 chirps, 0.6-1.4 s between phrases
static V birds(double secs,unsigned s){V a=blank(secs);std::mt19937 g(s);auto u=[&](double x,double y){return x+(y-x)*(g()/4294967296.0);};double t=0.05;while(t<secs-0.2){int n=3+(int)u(0,4);double f=u(2200,4500);for(int i=0;i<n;++i){double d=u(.07,.16);chirp(a,t,d,f*u(.9,1.1),f*u(.8,1.3),u(.3,.7));t+=d+u(.03,.08);}t+=u(.6,1.4);}hiss(a,.004,s+1);return a;}
// speech-like: words of 2-3 syllables, 90-140 ms between words, sentences 0.45-0.9 s apart
static V speech(double secs,unsigned s){V a=blank(secs);std::mt19937 g(s);auto u=[&](double x,double y){return x+(y-x)*(g()/4294967296.0);};double t=0.05;while(t<secs-0.3){int w=3+(int)u(0,5);for(int k=0;k<w;++k){int sy=1+(int)u(0,3);for(int i=0;i<sy;++i){double d=u(.11,.2);double f=u(110,170);for(int h=1;h<12;++h)chirp(a,t,d,f*h,f*h*u(.95,1.05),.25/h);t+=d+u(-.01,.02);}t+=u(.09,.14);}t+=u(.45,.9);}hiss(a,.002,s+1);return a;}
static V steps(double secs,unsigned s){V a=blank(secs);std::mt19937 g(s);auto u=[&](double x,double y){return x+(y-x)*(g()/4294967296.0);};int i=0;for(double t=.03;t<secs-.2;t+=u(.52,.6)){thud(a,t,.025,900,2.2*u(.7,1),s+31*i);thud(a,t+u(.09,.13),.03,1600,1.2*u(.7,1),s+31*i+7);++i;}hiss(a,.002,s+1);return a;}
static V rain(double secs,unsigned s){V a=blank(secs);std::mt19937 g(s);std::normal_distribution<float>n;Lp l(5000),e(.6);for(auto&x:a){double w=e(n(g))*60;x=(float)(.25*(1+.25*std::tanh(w))*l(n(g)));}for(double t=.3;t<secs;t+=.15+.9*(g()/4294967296.0))thud(a,t,.01,3000,.5,s+(unsigned)(t*100));return a;}
static V bell(double secs,unsigned s){V a=blank(secs);double f=300+40*(s%7);for(size_t i=0;i<a.size();++i){double t=i/SR;double x=0;int k=0;for(double r:{1.,2.,2.4,3.,4.5})x+=std::sin(6.2831853*f*r*t)*std::exp(-t/(1.6/(1+.6*k++)));a[i]=(float)(.2*x*std::min(1.,t/.001));}return a;}
static V hit(unsigned s){V a=blank(.4);thud(a,.002,.05,1500,2.5,s);return a;}
// what the loader does: first 8 s, leading near-silence trimmed (2 ms kept), 5 ms fade at the end (SkRender.h loadPacked)
static V load8(V x,double maxS=8){float pk=0;for(float v:x)pk=std::max(pk,std::abs(v));int st=0;while(st<(int)x.size()-1&&std::abs(x[st])<pk*.003f)++st;st=std::max(0,st-(int)(.002*SR));int len=std::min((int)x.size()-st,(int)(maxS*SR));V a(x.begin()+st,x.begin()+st+len);int f=std::min(len,(int)(.005*SR));for(int i=0;i<f;++i)a[len-1-i]*=(float)i/f;return a;}
template<class D> void put(D& d,int slot,const V& a){auto&m=d.memAudio();auto&t=d.memMeta();int cap=d.memSlotCap();if(m.size()<(size_t)d.memSlots()*cap)m.resize((size_t)d.memSlots()*cap,0.0f);float pk=0;int n=std::min(cap,(int)a.size());for(int i=0;i<n;++i){m[(size_t)slot*cap+i]=a[i];pk=std::max(pk,std::abs(a[i]));}t[slot*3]=(float)n;t[slot*3+1]=pk;t[slot*3+2]=1;}
// level (rms) of x round sample c over ms
static double lev(const float* x,int len,double c,double ms){int h=(int)(ms*.0005*SR),a=std::max(0,(int)c-h),b=std::min(len,(int)c+h);double s=0;for(int i=a;i<b;++i)s+=x[i]*x[i];return std::sqrt(s/std::max(1,2*h));}
static double loudest(const float* x,int len){double m=0;for(int c=0;c<len;c+=480)m=std::max(m,lev(x,len,c,50));return m;}
static V fire(double s,unsigned k){V a=blank(s);std::mt19937 g(k);std::normal_distribution<float>n;Lp l(600);for(auto&x:a)x=.12f*(float)l(n(g));for(double t=.02;t<s;t+=.02+.35*std::pow(g()/4294967296.0,2.))thud(a,t,.006+.01*(g()/4294967296.0),5000,.2+1.4*(g()/4294967296.0),k+(unsigned)(t*1e4));return a;}
static V gust(double s,unsigned k){V a=blank(s);std::mt19937 g(k);std::normal_distribution<float>n;Lp l(900);double ph=k;for(size_t i=0;i<a.size();++i){double t=i/SR,w=std::pow(.5+.5*std::sin(6.28*(t/3.1)+ph+std::sin(t*.9)),2.5)+.04;a[i]=(float)(w*l(n(g)));}return a;}
static V stream(double s,unsigned k){V a=blank(s);hiss(a,.1,k);std::mt19937 g(k+5);for(double t=.03;t<s;t+=.04+.25*(g()/4294967296.0))chirp(a,t,.03+.05*(g()/4294967296.0),400+900*(g()/4294967296.0),900+900*(g()/4294967296.0),.35);return a;}
