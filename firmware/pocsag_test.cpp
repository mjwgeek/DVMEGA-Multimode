// POCSAG (mode 6, TX only) host protocol and bit stream, against the
// MMDVM_HS protocol-1 behaviour: enable bit 0x20, data command 0x50, 68-byte
// batches, space in status byte 12, TX level at SET_CONFIG 17 and the paging
// frequency at SET_FREQ 10-13. Native only; no RF.
#include "modem.h"
#include "tx_service.h"
#include "rf_edge.h"
#include "rf_profile.h"
#include "rf_tx_plan.h"
#include "rx_guard.h"
#include <vector>
#include <cassert>
#include <cstdio>
static TxService svc;static RfEdge rf;static std::vector<uint8_t> output;
uint16_t transportSpace(){return svc.space();}void transportWrite(bool b){svc.write(b);}bool transportBusy(){return svc.clock.busy();}bool transportAccepting(){return svc.accepting();}bool transportClaimData(){return svc.claimData();}bool transportReleaseData(){return svc.releaseData();}void modemOutput(uint8_t b){output.push_back(b);}
static void send(uint8_t c,const std::vector<uint8_t>&p={}){output.clear();modemFeed(0xe0);modemFeed(p.size()+3);modemFeed(c);for(auto b:p)modemFeed(b);}
static void ack(uint8_t c){assert((output==std::vector<uint8_t>{0xe0,4,0x70,c}));}
static void nak(uint8_t c,uint8_t e){assert((output==std::vector<uint8_t>{0xe0,5,0x7f,c,e}));}
static std::vector<uint8_t> status(){send(1);assert(output.size()==14&&output[2]==1);return output;}
static std::vector<uint8_t> setFreq(uint32_t hz,uint32_t poc,size_t n){std::vector<uint8_t> f(n,0);for(int i=0;i<4;i++){f[1+i]=f[5+i]=hz>>(8*i);if(n>=14)f[10+i]=poc>>(8*i);}if(n>=10)f[9]=255;return f;}
static std::vector<uint8_t> batch(uint8_t seed){std::vector<uint8_t> b(68);for(unsigned i=0;i<68;i++)b[i]=uint8_t(seed+i*37);return b;}
// Clock the queued burst out; returns the transmitted bits.
static std::vector<bool> transmit(unsigned& txLatches){
 rf.reset(true);std::vector<bool> s;bool b=false,armed=false;txLatches=0;
 for(int j=0;j<200000;j++){
  if(!svc.before())break;modemTick();svc.after();
  if(!armed&&svc.clock.phase()==TxClock::RUNNING){assert(rf.arm(svc.clock,false,true));armed=true;}
  if(armed){auto ev=rf.edge(false,false,svc.clock,b);assert(!(ev&RfEdge::FAULT));if(ev&RfEdge::TX_BIT)s.push_back(b);if(ev&RfEdge::TX_LATCH){txLatches++;assert(rf.stageRX());}rf.edge(true,false,svc.clock,b);}
 }
 modemTick(); // POCSAG has no receiver: the first idle tick returns to mode 0
 return s;
}
static void bits(std::vector<bool>& v,uint8_t byte){for(uint8_t m=0x80;m;m>>=1)v.push_back((byte&m)!=0);}
int main(){
 const uint32_t voice=433450300,paging=439987500;
 // The POCSAG enable bit is accepted. SET_MODE 6 (as MMDVMHost sends before
 // each page) is refused until POCSAG can be tuned.
 std::vector<uint8_t> cfg(23,0);cfg[0]=0x82;cfg[1]=0x7f;cfg[2]=10;cfg[6]=1;cfg[17]=100;
 send(2,cfg);ack(2);
 auto c6=cfg;c6[3]=6;send(2,c6);nak(2,4);send(3,{6});nak(3,4);
 auto s=status();assert(output[3]==(0x3f|0x80)&&output[12]==0); // no frequency yet
 send(4,setFreq(voice,paging,14));ack(4);
 s=status();assert(s[4]==0&&s[12]==448/68);
 send(3,{6});ack(3);assert(modemActiveMode()==0);
 puts("POCSAG enable bit, status flags and idle space, SET_MODE 6 accepted once tunable PASS");

 // Two batches: retune to the paging frequency, preamble, both batches MSB
 // first in one burst, then back to idle on the voice frequency.
 send(0x50,std::vector<uint8_t>(67));nak(0x50,4);
 auto a=batch(1),b=batch(99);send(0x50,a);assert(output.empty());send(0x50,b);assert(output.empty());
 assert(modemActiveMode()==6&&modemRxHz()==paging&&modemTxLevel()==100);
 uint32_t reg;assert(uhfReg0(paging,false,reg)&&modemTxReg()==reg);
 s=status();assert(s[4]==6&&s[12]==448/68-2);
 // MMDVMHost's mode hang can end while pages are queued: SET_MODE 6 and 0
 // are accepted and the pages still go out; a voice mode must wait.
 send(3,{6});ack(3);send(3,{0});ack(3);send(3,{2});nak(3,5);assert(modemActiveMode()==6);
 unsigned latches;auto stream=transmit(latches);
 std::vector<bool> want;for(unsigned i=0;i<72U+10U*3U/2U;i++)bits(want,0xaa);for(auto x:a)bits(want,x);for(auto x:b)bits(want,x);
 assert(latches==1&&stream==want);
 assert(modemActiveMode()==0&&modemRxHz()==voice&&!modemTxPending());
 printf("two batches: %zu bits (87-byte preamble), one TX burst, back to idle PASS\n",stream.size());

 // The longest TX delay a host may set (50) gives 72+75 preamble bytes.
 cfg[2]=50;send(2,cfg);ack(2);send(0x50,a);assert(output.empty());stream=transmit(latches);
 assert(latches==1&&stream.size()==(147U+68U)*8U&&modemActiveMode()==0);
 puts("maximum TX delay: 147-byte preamble PASS");

 // Refused while the host holds a voice mode, or with POCSAG disabled.
 send(3,{2});ack(3);send(0x50,a);nak(0x50,2);send(3,{0});ack(3);
 auto off=cfg;off[1]=0x5f;send(2,off);ack(2);send(0x50,a);nak(0x50,2);assert(status()[12]==0);
 send(2,cfg);ack(2);
 puts("refused in a host-selected voice mode or when disabled PASS");

 // Older hosts send no paging frequency: POCSAG uses the TX frequency.
 send(4,setFreq(voice,0,10));ack(4);send(0x50,a);assert(modemRxHz()==voice);transmit(latches);assert(modemActiveMode()==0);
 // A paging frequency the DVMEGA cannot tune only disables POCSAG.
 send(4,setFreq(voice,148000000,14));ack(4);assert(status()[12]==0);send(0x50,a);nak(0x50,2);send(3,{6});nak(3,4);assert(modemActiveMode()==0);
 send(3,{1});ack(3);send(3,{0});ack(3);
 puts("legacy SET_FREQ uses the TX frequency; an untunable paging frequency disables only POCSAG PASS");

 // RF plan: 1200 bit/s 2FSK, 4.5 kHz at level 128, passes the RX guard.
 uint32_t plan[RX_PLAN_WORDS];assert(adfRxPlan(6,paging,false,plan)&&guardedRxPlanFor(6,paging,false,plan));
 assert(plan[1]==0x2A4F0093UL&&((plan[1]>>10)&0xff)==192&&((plan[1]>>6)&15)==2);
 uint32_t r2;assert(adfTxHostR2(plan[6],128,255,r2)&&((r2>>4)&7)==0&&((r2>>19)&511)==40&&!(r2&(3UL<<28)));
 assert(!adfRxPlan(6,148000000,false,plan));
 puts("POCSAG RF plan: 2FSK, 1200 bit/s, 4.5 kHz deviation, guarded PASS");
}
