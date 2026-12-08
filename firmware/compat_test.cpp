// Stock-parity checks on the MMDVM side: short SET_CONFIG frames from older
// hosts, the SET_FREQ sub-command byte, the stock power command, the protocol
// latch and the stock DMR/YSF (4FSK) PA bias. Native only; no RF.
#include "modem.h"
#include "rf_tx_plan.h"
#include "rf_profile.h"
#include "adf_rx_plan.h"
#include <vector>
#include <cassert>
#include <cstdio>
static std::vector<uint8_t> output;
void modemOutput(uint8_t b){output.push_back(b);}
static void send(uint8_t c,const std::vector<uint8_t>&p={}){output.clear();modemFeed(0xe0);modemFeed(p.size()+3);modemFeed(c);for(auto b:p)modemFeed(b);}
static void ack(uint8_t c){assert((output==std::vector<uint8_t>{0xe0,4,0x70,c}));}
static void nak(uint8_t c,uint8_t e){assert((output==std::vector<uint8_t>{0xe0,5,0x7f,c,e}));}
int main(){
 assert(modemProtocol()==0);
 // A DV-RPTR handshake after MMDVM has latched is ignored.
 send(0);assert(output[3]==1&&modemProtocol()==1);
 output.clear();for(uint8_t b:{0xd0,1,0,0x11,0,0x0b})modemFeed(b);assert(output.empty()&&modemProtocol()==1);
 send(0);assert(output[3]==1);
 puts("MMDVM protocol latch ignores a later DV-RPTR handshake PASS");

 // SET_CONFIG: 6 payload bytes are refused, 7 are enough.
 std::vector<uint8_t> cfg={0x80,0x1f,10,0,128,128,1};
 std::vector<uint8_t> six(cfg.begin(),cfg.end()-1);send(2,six);nak(2,4);
 send(2,cfg);ack(2);send(3,{1});ack(3);assert(modemTxLevel()==128);send(3,{0});ack(3);
 // The 2018 MMDVMHost layout: 17 payload bytes, levels at 9..12 and 15.
 std::vector<uint8_t> old(17,0);old[0]=0x80;old[1]=0x1f;old[6]=1;old[9]=11;old[10]=22;old[11]=33;old[12]=44;old[15]=55;
 send(2,old);ack(2);
 const uint8_t modes[]={1,2,3,4,5},levels[]={11,22,33,44,55};
 for(int i=0;i<5;i++){send(3,{modes[i]});ack(3);assert(modemTxLevel()==levels[i]);send(3,{0});ack(3);}
 // Every length from 7 to 23 is accepted, with absent levels at 128.
 for(uint8_t n=7;n<=23;n++){std::vector<uint8_t> c(n,0);c[0]=0x80;c[1]=0x5f;c[6]=1;for(uint8_t i=7;i<n;i++)c[i]=200;send(2,c);ack(2);
  const uint8_t m[]={1,2,3,4,5,7},at[]={9,10,11,12,15,21};
  for(int i=0;i<6;i++){send(3,{m[i]});ack(3);assert(modemTxLevel()==(n>at[i]?200:128));send(3,{0});ack(3);}}
 puts("SET_CONFIG from 7 to 23 payload bytes, older host layouts and level defaults PASS");

 // SET_FREQ: byte 0 must be 0 for frequencies.
 const uint32_t hz=433450300;std::vector<uint8_t> f(10,0);for(int i=0;i<4;i++)f[1+i]=f[5+i]=hz>>(8*i);
 f[9]=200;send(4,f);ack(4);assert(modemRxHz()==hz&&modemRFPower()==200);
 std::vector<uint8_t> legacy(f.begin(),f.end()-1);send(4,legacy);ack(4);assert(modemRFPower()==200);
 f[0]=2;send(4,f);nak(4,4);f[0]=0;
 // Stock power command E0 0C 04 01 PP + 7 bytes, PP clamped to 1..63.
 std::vector<uint8_t> pw(9,0);pw[0]=1;
 pw[1]=40;send(4,pw);ack(4);assert(modemRFPower()==160&&modemRxHz()==hz);
 pw[1]=0;send(4,pw);ack(4);assert(modemRFPower()==4);
 pw[1]=99;send(4,pw);ack(4);assert(modemRFPower()==252);
 send(4,legacy);ack(4);assert(modemRFPower()==252);
 send(4,{1});nak(4,4);
 // RX and TX may differ (MMDVMHost RXOffset/TXOffset); each is checked.
 {const uint32_t rxo=433450300+250,txo=433450300-120;std::vector<uint8_t> o(10,0);for(int i=0;i<4;i++){o[1+i]=rxo>>(8*i);o[5+i]=txo>>(8*i);}o[9]=200;
  send(4,o);ack(4);assert(modemRxHz()==rxo&&modemTxHz()==txo);uint32_t w;assert(uhfReg0(rxo,true,w)&&modemRxReg()==w&&uhfReg0(txo,false,w)&&modemTxReg()==w);
  const uint32_t bad=451000000;for(int i=0;i<4;i++)o[5+i]=bad>>(8*i);send(4,o);nak(4,4);assert(modemTxHz()==txo);}
 puts("SET_FREQ sub-command, stock power command, power retention, separate RX/TX offsets PASS");

 // PA bias: 9 uA (code 2) on request, 11 uA (code 3) otherwise.
 unsigned cases=0;
 for(uint8_t m:{1,2,3,4,5,7})for(bool low:{false,true}){uint32_t p[RX_PLAN_WORDS],r0,r2;assert(adfRxPlan(m,hz,low,p));
  for(unsigned power=0;power<256;power++)for(bool lb:{false,true}){assert(adfTxHostWords(hz,p[6],128,power,r0,r2,lb));
   uint32_t pa=power?((uint32_t(power>>2)<<13)|(uint32_t(lb?0x21:0x31)<<7)):0;assert((r2&TX_PA_MASK)==pa);
   if(power)assert(((r2>>11)&3)==(lb?2U:3U));++cases;}}
 printf("%u PA bias/power words PASS (no RF)\n",cases);
}
