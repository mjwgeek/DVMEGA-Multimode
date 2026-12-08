#include "modem.h"
#include "rf_profile.h"
#include "scan.h"
#ifndef __AVR__
#include <vector>
#include <cassert>
#include <cstdio>
static std::vector<uint8_t> output;
void modemOutput(uint8_t b){output.push_back(b);}
static void send(uint8_t c,const std::vector<uint8_t>&p={}){output.clear();modemFeed(0xe0);modemFeed(p.size()+3);modemFeed(c);for(auto b:p)modemFeed(b);}
static void ack(uint8_t c){assert((output==std::vector<uint8_t>{0xe0,4,0x70,c}));}
static void nak(uint8_t c,uint8_t e){assert((output==std::vector<uint8_t>{0xe0,5,0x7f,c,e}));}
static void status(uint8_t m){send(1);assert(output.size()==14&&output[0]==0xe0&&output[1]==14&&output[2]==1&&output[4]==m&&output[3]==0x9f&&output[12]==0);}
static void drain(){for(int i=0;i<3000;i++)modemTick();}
static void test(){
 for(uint32_t hz=420000000;hz<=450000000;hz+=125){for(int rx=0;rx<2;rx++){uint32_t word;assert(uhfReg0(hz,rx,word));uint64_t scaled=(uint64_t(hz)-(rx?100000:0))*32768;uint32_t q=(scaled+3686400)/7372800;assert(((word>>4)&0x7fffff)==q);assert((word>>27)==(rx?3U:2U));}}
 uint32_t invalid=0;assert(!uhfReg0(419999999,false,invalid));assert(!uhfReg0(450000001,true,invalid));puts("480002 offline UHF divider test cases PASS");
 send(0);assert(output.size()==output[1]&&output[3]==1);send(0,{1});nak(0,4);
 for(int i=0;i<3;i++){modemFeed(0xe0);modemFeed(i);send(0);assert(output[3]==1);}
 modemFeed(0xe0);modemFeed(255);modemFeed(0x90);for(int i=0;i<252;i++)modemFeed(0xe0);send(0);assert(output[3]==1);
 modemFeed(0xe0);modemFeed(100);modemFeed(1);modemResetParser();send(0);assert(output[3]==1);
 std::vector<uint8_t> cfg(23);cfg[1]=0x5f;cfg[6]=1;send(2,cfg);nak(2,6);cfg[0]=0x83;send(2,cfg);ack(2);assert(modemInvertRX()&&modemInvertTX());status(0);assert(output[13]==0);
 std::vector<uint8_t> f(9);uint32_t hz=433450300;for(int i=0;i<4;i++)f[1+i]=f[5+i]=hz>>(i*8);send(4,f);ack(4);assert(modemRxHz()==hz&&modemTxHz()==hz);f[5]^=1;send(4,f);ack(4);assert(modemRxHz()==hz&&modemTxHz()==(hz^1));f[5]^=1;send(4,f);ack(4);assert(modemTxHz()==hz);
 status(0);assert(output[13]==9&&output[10]==3);send(3,{6});nak(3,4);send(0x50,{0});nak(0x50,2);send(0x40,{0});nak(0x40,4);status(0);
 const uint8_t modes[]={1,2,3,4,5,7},cmds[]={0x10,0x1a,0x20,0x31,0x40,0x45},sizes[]={41,34,121,217,49,49};
 for(int i=0;i<6;i++){auto before=modemBits();send(cmds[i],std::vector<uint8_t>(sizes[i]));assert(output.empty());status(modes[i]);send(3,{0});nak(3,5);send(4,f);nak(4,5);drain();assert(modemBits()>before);status(modes[i]);assert(output[5]==0);send(3,{0});ack(3);status(0);printf("mode %u host TX / busy switch / drain PASS\n",modes[i]);}
 send(3,{5});ack(3);send(0x40,std::vector<uint8_t>(49));assert(output.empty());for(int i=0;i<8;i++){send(0x40,std::vector<uint8_t>(49));assert(output.empty());}send(0x40,std::vector<uint8_t>(49));nak(0x40,5);drain();send(3,{0});ack(3);
 ModeScan scan; assert(scan.tick(65000));assert(modemActiveMode()==1);status(0);
 assert(!scan.tick(65199));assert(scan.tick(65200));assert(modemActiveMode()==2);status(0);
 assert(!scan.tick(65535));assert(scan.tick(64));assert(modemActiveMode()==3);status(0);
 assert(scan.tick(264));assert(modemActiveMode()==4);assert(scan.tick(464));assert(modemActiveMode()==5);assert(scan.tick(664));assert(modemActiveMode()==7);assert(scan.tick(864));assert(modemActiveMode()==1);
 send(3,{5});ack(3);assert(!scan.tick(2000));assert(modemActiveMode()==5);send(3,{0});ack(3);
 assert(scan.tick(2001));send(0x40,std::vector<uint8_t>(49));assert(output.empty());status(5);assert(!scan.tick(2500));drain();send(3,{0});ack(3);
 assert(modemScanSelect(5));output.clear();uint8_t scanSync[48]={0xcd,0xf5,0x90};for(auto b:scanSync)for(int i=7;i>=0;i--)modemRxBit((b>>i)&1);assert(modemDecoded());status(5);assert(!scan.tick(3000));modemRxReset();assert(!modemDecoded());assert(modemHostMode()==0);send(3,{0});ack(3);
 puts("six-mode idle scan, timer rollover, explicit selection, TX preemption, decode lock and overflow recovery PASS");
 send(3,{5});ack(3);output.clear();uint8_t sync[48]={0xcd,0xf5,0x90};for(auto b:sync)for(int i=7;i>=0;i--)modemRxBit((b>>i)&1);assert(output.size()==52&&output[2]==0x40);send(3,{0});nak(3,5);
 puts("parser bounds, recovery, config atomicity, frequency endian, P25/NXDN/M17, backpressure and NXDN RX framing PASS");
}
int main(){test();}
#else
// AVR compile target intentionally exercises the integrated code via memory only.
// No UART/GPIO/RF writes. The lab executable must not be flashed.
volatile uint8_t labInput,labOutput;
volatile uint32_t labCount;
void modemOutput(uint8_t b){labOutput=b;}
int main(){for(;;){modemFeed(labInput);modemRxBit(labInput&1);modemTick();labCount=modemBits()^modemRxHz()^modemTxHz()^modemRxReg()^modemTxReg();}}
#endif
