// MMDVMCal's BER tests over protocol 1, as Pi-Star MCP runs them: the
// start-up states 99 and 98 (flagged duplex) taken as idle, the BER modes
// as ordinary simplex modes, and frequency and config steps accepted while a
// stream is being received. Native only; no RF.
#include "modem.h"
#include <vector>
#include <cassert>
#include <cstdio>
static std::vector<uint8_t> output;
void modemOutput(uint8_t b){output.push_back(b);}
static void send(uint8_t c,const std::vector<uint8_t>&p={}){output.clear();modemFeed(0xe0);modemFeed(p.size()+3);modemFeed(c);for(auto b:p)modemFeed(b);}
static void ack(uint8_t c){assert((output==std::vector<uint8_t>{0xe0,4,0x70,c}));}
static void nak(uint8_t c,uint8_t e){assert((output==std::vector<uint8_t>{0xe0,5,0x7f,c,e}));}
// MMDVMCal's writeConfig1: 24 payload bytes, duplex unless a BER test.
static std::vector<uint8_t> config(uint8_t state,bool duplex,uint8_t enabled){
 std::vector<uint8_t> p(24,128);p[0]=duplex?0:0x80;p[1]=enabled;p[2]=0;p[3]=state;p[6]=1;return p;}
// MMDVMCal's setFrequency for an MMDVM_HS: RX, TX, RF power.
static std::vector<uint8_t> freq(uint32_t hz){std::vector<uint8_t> f(10,0);for(int i=0;i<4;i++)f[1+i]=f[5+i]=uint8_t(hz>>(8*i));f[9]=255;return f;}
static void nxdnSync(){uint8_t sync[48]={0xcd,0xf5,0x90};for(auto b:sync)for(int i=7;i>=0;i--)modemRxBit((b>>i)&1);}
int main(){
 // Start-up: state 99 flagged duplex, the frequency, then state 98.
 send(2,config(99,true,0));ack(2);assert(modemActiveMode()==0);
 send(4,freq(433450000));ack(4);
 send(2,config(98,true,0));ack(2);assert(modemActiveMode()==0);
 send(1);assert(output.size()==14&&output[4]==0);
 puts("MMDVMCal start-up states 99 and 98 accepted as idle PASS");

 // Its transmit and RSSI calibration states are refused, as is CAL_DATA;
 // a voice mode still needs the simplex flag.
 for(uint8_t s:{92,96,97,100,101})send(2,config(s,true,0)),nak(2,4);
 send(8,{1});nak(8,2);
 send(2,config(5,true,0x10));nak(2,6);
 puts("other calibration states and CAL_DATA refused PASS");

 // The BER tests (keys k b J j n) select one mode, simplex.
 const uint8_t modes[5]={1,2,3,4,5};
 for(uint8_t m:modes){send(2,config(m,false,uint8_t(1U<<(m-1))));ack(2);assert(modemActiveMode()==m);}
 puts("BER test modes D-Star, DMR, YSF, P25, NXDN PASS");

 // A sweep step while a stream is received: the stream is reported lost,
 // then the step is acknowledged and the receiver starts again.
 output.clear();nxdnSync();assert(modemDecoded()&&output.size()==52&&output[2]==0x40);
 send(4,freq(433450500));assert((output==std::vector<uint8_t>{0xe0,3,0x41,0xe0,4,0x70,4}));
 assert(!modemDecoded()&&modemActiveMode()==5&&modemRxHz()==433450500);
 nxdnSync();assert(modemDecoded());
 send(2,config(5,false,0x10));assert((output==std::vector<uint8_t>{0xe0,3,0x41,0xe0,4,0x70,2}));
 assert(!modemDecoded()&&modemActiveMode()==5);
 puts("frequency and config steps while receiving: stream lost, step acknowledged PASS");
}
