// The real Masonry and Hollow processors in one program: the room link (eight rooms, saved rooms, undo, a crashed writer), the shared presets, the
// surround channels and the dry path. Needs JUCE: run tests/link_test.sh (it uses the build folder of tools/screenshots). About 20 s, most of it
// waiting for the link's own timeouts. Synthetic signals only.
#include <juce_audio_utils/juce_audio_utils.h>
#include "MasonryProcessor.h"
#include "HollowProcessor.h"
#include <cstdio>
juce::AudioProcessor* mkM(); juce::AudioProcessor* mkH();
using M=MasonryAudioProcessor; using H=HollowAudioProcessor;
static int fails=0; static void ck(bool c,const char*w){printf("%s %s\n",c?"ok  ":"FAIL",w);if(!c)++fails;}
static std::unique_ptr<M> nm(){return std::unique_ptr<M>(static_cast<M*>(mkM()));} static std::unique_ptr<H> nh(){return std::unique_ptr<H>(static_cast<H*>(mkH()));}
template<class P> void set(P&p,const char*id,float v){auto*q=p.apvts.getParameter(id);q->setValueNotifyingHost(q->convertTo0to1(v));}
template<class P> float get(P&p,const char*id){return p.apvts.getRawParameterValue(id)->load();}
template<class...P> void tick(P&...p){(p.roomLink()->tickForTest(),...);}
template<class...P> void ticks(double s,P&...p){for(int i=0;i<(int)(s*10);++i){tick(p...);juce::Thread::sleep(100);}}
static bool near(float a,float b,float t=0.006f){return std::abs(a-b)<t;}
template<class P> juce::MemoryBlock save(P&p){juce::MemoryBlock b;p.getStateInformation(b);return b;}
template<class P> void load(P&p,const juce::MemoryBlock&b){p.setStateInformation(b.getData(),(int)b.getSize());}
static void layout(juce::AudioProcessor&p,int in,int out){juce::AudioProcessor::BusesLayout l;auto s=[](int n){return n==1?juce::AudioChannelSet::mono():n==2?juce::AudioChannelSet::stereo():n==6?juce::AudioChannelSet::create5point1():juce::AudioChannelSet::create7point1();};l.inputBuses.add(s(in));l.outputBuses.add(s(out));if(!p.setBusesLayout(l))printf("layout refused %d %d\n",in,out);p.setRateAndBufferSizeDetails(48000,512);p.prepareToPlay(48000,512);}
int main(){ juce::ScopedJuceInitialiser_GUI gui; juce::MemoryBlock sm,sh,smB;
 {auto m=nm();auto h=nh();tick(*m,*h);
  set(*m,"roomW",20.01f);tick(*m,*h);ck(near(get(*h,"roomW"),20.01f),"size follows");
  set(*m,"roomW",20.02f);tick(*m,*h);ck(near(get(*h,"roomW"),20.02f,.004f),"a single step follows");
  set(*h,"occupancy",.4f);tick(*h,*m);set(*m,"matW",4);tick(*m,*h);ck(near(get(*h,"occupancy"),.4f)&&get(*h,"matW")==4,"occupancy survives Masonry's edits");
  set(*m,"distScale",2.f);tick(*m,*h);{float x,y,z;h->sourcePosition(x,y,z);masonry::View v;juce::AudioBuffer<float>b(8,512);juce::MidiBuffer mb;layout(*m,2,8);for(int i=0;i<8;++i){b.clear();m->processBlock(b,mb);}m->getView(v);ck(near(x,v.srcX,.2f)&&near(y,v.srcY,.2f)&&near(z,v.srcZ,.2f),"Distance moves the source in Hollow as in Masonry");printf("     hollow %.2f %.2f %.2f masonry %.2f %.2f %.2f\n",x,y,z,v.srcX,v.srcY,v.srcZ);
   h->bakeDistance();tick(*h,*m);ck(near(get(*m,"distScale"),1.f)&&near(get(*m,"srcY"),y,.02f),"placing the source in Hollow puts the Distance into the position");}
  // no echo
  {auto*l=m->roomLink();juce::String a=m->roomToText();for(int i=0;i<10;++i)tick(*m,*h);ck(a==m->roomToText(),"nothing drifts while idle");(void)l;}
  // undo
  h->editorState.undoSnap=h->undoParams().values();h->editorState.undoStack.push_back(h->editorState.undoSnap);set(*h,"mix",80);h->editorState.undoSnap=h->undoParams().values();
  for(int i=0;i<30;++i){set(*m,"roomD",10+i*.5f);tick(*m,*h);}ck(h->editorState.undoStack.size()==1,"30 edits next door leave the undo list alone");
  h->undoParams().set(h->editorState.undoStack.back());ck(near(get(*h,"mix"),35)&&near(get(*h,"roomD"),24.5f),"undo here takes back only the edit made here");tick(*h,*m);ck(near(get(*m,"roomD"),24.5f),"and does not move the room next door");
  // position-private
  h->roomLink()->setSharesPositions(false);tick(*h);set(*h,"srcX",3);tick(*h,*m);ck(!near(get(*m,"srcX"),3),"own positions stay own");set(*m,"roomW",30);set(*m,"srcX",7);tick(*m,*h);ck(near(get(*h,"roomW"),30)&&near(get(*h,"srcX"),3),"size follows, positions do not");
  h->roomLink()->setSharesPositions(true);tick(*h,*m);ck(near(get(*h,"srcX"),7),"sharing again takes the room's positions");
  sm=save(*m);sh=save(*h);
  // rooms
  auto m2=nm();tick(*m2);ck(near(get(*m2,"roomW"),30),"a new instance joins the live room");
  m2->roomLink()->setRoom(2);tick(*m2);set(*m2,"roomW",5);tick(*m2,*m,*h);ck(near(get(*m,"roomW"),30)&&near(get(*h,"roomW"),30),"room 2 is separate");
  auto h2=nh();h2->roomLink()->setRoom(2);tick(*h2);ck(near(get(*h2,"roomW"),5),"and two share room 2");ck(m2->roomLink()->label()=="LINKED 2","label");
  auto mn=m->roomLink()->menu();ck(mn.getNumItems()==10,"menu");
 }
 // project A just closed (its room looks alive); make project B
 {auto m=nm();auto x=nm();m->roomLink()->setLinked(false);tick(*m);set(*m,"roomW",8);m->roomLink()->setRoom(1);
  // ghost: room 1 is still fresh with 30 m; B is a saved 8 m
  smB=save(*m);}
 {auto g=nm();tick(*g);}  // keep the ghost beating once more
 {auto m=nm();load(*m,smB);tick(*m);ck(near(get(*m,"roomW"),8),"a loaded room is not overwritten by a project just closed");ticks(4.2,*m);ck(near(get(*m,"roomW"),8)&&m->roomLink()->room()==1&&m->roomLink()->linked(),"and gets its room once that is gone");
  // open A while B is live: must keep both, and A's pair must end in one room
  auto a=nm();auto b=nh();load(*a,sm);load(*b,sh);ticks(4.2,*m,*a,*b);ck(near(get(*m,"roomW"),8),"B kept");ck(near(get(*a,"roomW"),30)&&near(get(*b,"roomW"),30)&&near(get(*b,"occupancy"),.4f),"A kept");ck(a->roomLink()->room()!=1&&a->roomLink()->room()==b->roomLink()->room(),"A's pair shares a free room");
  set(*a,"roomW",31);tick(*a,*b,*m);ck(near(get(*b,"roomW"),31)&&near(get(*m,"roomW"),8),"and stays linked");
  // stuck lock
  auto*s=sk::roomlink::mapShared(1);s->seq.fetch_add(1);set(*m,"roomW",9);tick(*m);ticks(1.5,*m);ck((s->seq.load()&1)==0&&near(s->v[0],9),"a lock left by a crash is released");
 }
 // old states
 {auto h=nh();h->roomLink()->setLinked(false);std::unique_ptr<juce::XmlElement> x(juce::AudioProcessor::getXmlFromBinary(sh.getData(),(int)sh.getSize()));for(auto*e=x->getFirstChildElement();e;){auto*n=e->getNextElement();const auto id=e->getStringAttribute("id");if(id=="stereoTrack"||id=="afterMasonry"||id=="feedAll")x->removeChildElement(e,true);e=n;}juce::MemoryBlock b;juce::AudioProcessor::copyXmlToBinary(*x,b);load(*h,b);ck(get(*h,"stereoTrack")==0&&get(*h,"afterMasonry")==0,"an old session keeps the old stereo path");auto h2=nh();load(*h2,sh);ck(get(*h2,"stereoTrack")==1,"a new one does not");}
 // Room Level (Masonry 1.28): new instances play the quieter Room, sessions from before it keep the old level, in Masonry and in Hollow, and a linked Hollow follows
 {auto strip=[](const juce::MemoryBlock&in,const char*gone){std::unique_ptr<juce::XmlElement> x(juce::AudioProcessor::getXmlFromBinary(in.getData(),(int)in.getSize()));x->removeAttribute(gone);for(auto*e=x->getFirstChildElement();e;){auto*n=e->getNextElement();if(e->getStringAttribute("id")==gone)x->removeChildElement(e,true);e=n;}juce::MemoryBlock b;juce::AudioProcessor::copyXmlToBinary(*x,b);return b;};
  auto m=nm();auto h=nh();m->roomLink()->setLinked(false);h->roomLink()->setLinked(false);ck(get(*m,"roomLevel")==1&&h->masonryRoomLevel()==1,"new instances have the quieter Room");
  const auto a=save(*m),b=save(*h);auto m2=nm();auto h2=nh();load(*m2,strip(a,"roomLevel"));load(*h2,strip(b,"masonryLevel"));ck(get(*m2,"roomLevel")==0&&h2->masonryRoomLevel()==0,"older sessions keep the old level");
  load(*m2,save(*m2));load(*h2,save(*h2));ck(get(*m2,"roomLevel")==0&&h2->masonryRoomLevel()==0,"and still do when saved again");load(*m2,a);load(*h2,b);ck(get(*m2,"roomLevel")==1&&h2->masonryRoomLevel()==1,"a new session opens quieter");
  for(int i=0;i<M::presetCount();i+=7){set(*m2,"roomLevel",0);m2->applyPreset(i);if(get(*m2,"roomLevel")!=0)ck(false,"a preset leaves Room Level alone");}
  auto m3=nm();auto h3=nh();m3->roomLink()->setRoom(7);h3->roomLink()->setRoom(7);tick(*m3,*h3);set(*m3,"roomLevel",0);tick(*m3,*h3);ck(h3->masonryRoomLevel()==0,"Hollow follows the Room Level of a linked Masonry");}
 // audio: pass-through, transparency at Mix 0, series
 auto test=[&](juce::AudioProcessor&p,const char*n){for(auto io:{std::pair<int,int>{8,8},{6,6},{2,2}}){layout(p,io.first,io.second);juce::AudioBuffer<float>b(io.first,512);juce::MidiBuffer mb;double err=0;for(int k=0;k<40;++k){for(int c=0;c<io.first;++c)for(int i=0;i<512;++i)b.setSample(c,i,.1f*std::sin((k*512+i)*(.01f+.003f*c)));juce::AudioBuffer<float>w(b);p.processBlock(b,mb);if(k>4)for(int c=0;c<io.first;++c)for(int i=0;i<512;++i)err=std::max(err,(double)std::abs(b.getSample(c,i)-w.getSample(c,i)));}printf("%s %s %d in %d out at Mix 0: error %.2g\n",err<1e-6?"ok  ":"FAIL",n,io.first,io.second,err);if(err>=1e-6)++fails;}};
 {auto m=nm();auto h=nh();set(*m,"mix",0);set(*h,"mix",0);test(*m,"Masonry");test(*h,"Hollow");}
 // a bad sample from the plugin before this one must not stay in the headphone filters (it did, until a reload)
 auto poison=[&](auto&p,const char*n){set(p,"stereoTrack",0);set(p,"preview",1);for(int io:{2,8}){layout(p,io,io);juce::MidiBuffer mb;int bad=0;float pk=0;for(int k=0;k<20;++k){juce::AudioBuffer<float>b(io,512);for(int c=0;c<io;++c)for(int i=0;i<512;++i)b.setSample(c,i,.2f*std::sin(.05f*(float)(i+k*512)));
  if(k==3){b.setSample(0,100,std::numeric_limits<float>::quiet_NaN());b.setSample(io-1,200,std::numeric_limits<float>::infinity());}p.processBlock(b,mb);for(int c=0;c<io;++c)for(int i=0;i<512;++i){float x=b.getSample(c,i);if(!std::isfinite(x))++bad;else if(k>15)pk=std::max(pk,std::abs(x));}}
  ck(bad==0&&pk>.01f,(juce::String(n)+" on "+juce::String(io)+" channels gets over a bad sample ("+juce::String(bad)+" bad)").toRawUTF8());}};
 {auto m=nm();auto h=nh();poison(*m,"Masonry");poison(*h,"Hollow");}
 // all presets: same room in both, finite, level
 {auto m=nm();auto h=nh();m->roomLink()->setLinked(false);h->roomLink()->setLinked(false);int bad=0;for(int i=0;i<M::presetCount();++i){m->applyPreset(i);h->applyPreset(i);sk::room::RoomData a,b;h->currentRoom(b);sk::room::fromText(m->roomToText().toStdString(),a);a.occupancy=b.occupancy;a.openness=b.openness;if(!sk::roomlink::same(a,b)||M::presetName(i)!=H::presetName(i)){++bad;printf("  differs: %s\n",M::presetName(i).toRawUTF8());}}ck(bad==0&&M::presetCount()==H::presetCount(),"every preset is in both, the same name and room");
  for(int out:{2,8}){float pk=0,pi=0;layout(*m,2,out);layout(*h,2,out);for(int i=0;i<M::presetCount();++i){m->applyPreset(i);h->applyPreset(i%H::presetCount());set(*h,"afterMasonry",1);m->reset();juce::MidiBuffer mb;unsigned r=1;for(int k=0;k<60;++k){juce::AudioBuffer<float>b(out,512);b.clear();for(int c=0;c<2;++c)for(int j=0;j<512;++j){r=r*1664525u+1013904223u;b.setSample(c,j,.2f*(float)(int)r/2147483648.f);}m->processBlock(b,mb);h->processBlock(b,mb);const float q=b.getMagnitude(0,512);if(!std::isfinite(q))pi=1;pk=std::max(pk,q);}}printf("     both in series on %d channels, every preset: peak %.2f\n",out,pk);ck(pi==0&&pk<=1.0001f,"finite and under full scale");}}
 printf(fails?"%d FAILED\n":"ALL OK\n",fails);return fails;}
