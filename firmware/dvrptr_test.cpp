// DV-RPTR host protocol, as the stock HR3.26 firmware speaks it.
// Native only; no RF.
#include "modem.h"
#include "Globals.h"
#include <vector>
#include <cassert>
#include <cstdio>
#include <cstring>
static std::vector<uint8_t> out;
void modemOutput(uint8_t b){out.push_back(b);}
// Independent CRC-16, poly 0x1021, init 0, not reflected.
static uint16_t crc(const std::vector<uint8_t>& v,size_t n){uint16_t c=0;for(size_t i=0;i<n;i++){c^=uint16_t(v[i]<<8);for(int k=0;k<8;k++)c=(c&0x8000)?uint16_t((c<<1)^0x1021):uint16_t(c<<1);}return c;}
static void feed(const std::vector<uint8_t>& v){out.clear();for(auto b:v)modemFeed(b);}
static std::vector<uint8_t> dv(uint8_t cmd,const std::vector<uint8_t>& payload){
 std::vector<uint8_t> f={0xd0,uint8_t(payload.size()+1),0,cmd};f.insert(f.end(),payload.begin(),payload.end());
 uint16_t c=crc(f,f.size());f.push_back(c>>8);f.push_back(uint8_t(c));return f;}
static void frame(uint8_t len,uint8_t cmd){
 assert(out.size()==size_t(len)+5);assert(out[0]==0xd0&&out[1]==len&&out[2]==0&&out[3]==cmd);
 uint16_t c=crc(out,out.size()-2);assert(out[out.size()-2]==(c>>8)&&out.back()==uint8_t(c));}
static void drain(){for(int i=0;i<20000;i++)modemTick();}
int main(){
 // Stock's CRC (table at 0x0168, routine 0x2738: poly 0x1021, init 0, MSB
 // first, high byte sent first) is CRC-16/XMODEM; check its published value.
 // The handshake's trailing 00 0B is a fixed pattern, not a CRC.
 assert(crc({'1','2','3','4','5','6','7','8','9'},9)==0x31c3);
 // Before the latch, other DV-RPTR frames are ignored.
 feed(dv(0x12,{}));assert(out.empty()&&modemProtocol()==0);
 feed({0xd0,1,0,0x11,0,0x0b});frame(0x11,0x91);
 assert(memcmp(&out[4],"\x61\x32" "DV-MEGA R3.26A",16)==0);
 assert(modemProtocol()==2&&modemActiveMode()==1&&modemRxHz()==435000000UL);
 assert(!modemInvertRX()&&modemInvertTX());
 // MMDVM frames are ignored once DV-RPTR has latched.
 feed({0xe0,3,0});assert(out.empty());feed({0xe0,3,1});assert(out.empty());
 puts("DV-RPTR handshake, version reply, CRC and protocol latch PASS");

 feed(dv(0x12,{}));frame(5,0x92);assert(out[4]==0x13&&out[5]==0x09&&out[6]==0x10&&out[7]==0x01);
 const uint32_t hz=433450300;
 feed(dv(0x14,{0xc1,0,0,uint8_t(hz),uint8_t(hz>>8),uint8_t(hz>>16),uint8_t(hz>>24)}));frame(2,0x94);assert(out[4]==6);
 assert(modemRxHz()==hz&&modemTxHz()==hz);
 feed(dv(0x14,{0x00,0,0,1,2,3,4}));frame(2,0x94);assert(modemRxHz()==hz);
 feed(dv(0x10,{5}));frame(2,0x90);assert(out[4]==6);
 feed(dv(0x10,{}));frame(8,0x90);assert(out[4]==0x47&&out[5]==0&&out[6]==1&&out[7]==0x15&&out[8]==0xfc&&out[9]==0&&out[10]==0);
 puts("DV-RPTR serial, config/frequency and status replies PASS");

 uint8_t hdr[41];for(int i=0;i<41;i++)hdr[i]=uint8_t(i*7);
 out.clear();serial.writeDStarHeader(hdr,41);frame(0x2f,0x17);uint8_t sid=out[4];
 assert(out[5]==0&&out[6]==0&&out[7]==0&&memcmp(&out[8],hdr,41)==0&&out[49]==0);
 uint8_t sync[12]={1,2,3,4,5,6,7,8,9,0x55,0x2d,0x16},voice[12]={9,8,7,6,5,4,3,2,1,0x11,0x22,0x33};
 out.clear();serial.writeDStarData(sync,12);frame(0x13,0x19);
 assert(out[4]==sid&&out[5]==0&&out[6]==0xe8&&out[7]==3&&memcmp(&out[8],sync,12)==0&&out[20]==0&&out[21]==0);
 for(int i=1;i<=22;i++){out.clear();serial.writeDStarData(voice,12);frame(0x13,0x19);assert(out[5]==(i%21));}
 out.clear();serial.writeDStarEOT();frame(3,0x1a);assert(out[4]==sid);
 // Joining a stream with no header still gets a new stream id; loss is an EOT.
 out.clear();serial.writeDStarData(voice,12);frame(0x13,0x19);assert(out[4]==uint8_t(sid+1));
 out.clear();serial.writeDStarLost();frame(3,0x1a);assert(out[4]==uint8_t(sid+1));
 out.clear();serial.writeDStarHeader(hdr,41);frame(0x2f,0x17);assert(out[4]==uint8_t(sid+2));
 puts("DV-RPTR RX header, voice frame counter, late entry, EOT and loss reports PASS");

 auto before=modemBits();
 std::vector<uint8_t> h(44,0);for(int i=0;i<41;i++)h[3+i]=hdr[i];
 feed(dv(0x16,{}));assert(out.empty());
 feed(dv(0x17,h));assert(out.empty());
 for(int i=0;i<5;i++){feed(dv(0x19,std::vector<uint8_t>(16,uint8_t(i))));assert(out.empty());}
 feed(dv(0x10,{}));frame(8,0x90);assert((out[5]&2)&&out[6]==5&&out[10]==5);
 feed(dv(0x1a,{}));assert(out.empty());
 drain();assert(modemBits()>before);
 feed(dv(0x10,{}));frame(8,0x90);assert(!(out[5]&2)&&out[6]==1&&out[9]==0);
 puts("DV-RPTR TX header, data, EOT and status flags PASS");

 // Losing the host lease keeps D-Star receive selected.
 modemHostLost();assert(modemActiveMode()==1&&modemProtocol()==2);
 feed(dv(0x12,{}));frame(5,0x92);
 puts("DV-RPTR host-loss recovery PASS");
}
