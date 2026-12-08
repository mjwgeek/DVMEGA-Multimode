// Derived protocol layout: MMDVM_HS SerialPort.cpp, GPL-2.0-or-later.
// See LICENCE and original protocol classes for copyright notices.
#include "Globals.h"
#include "modem.h"
#include "rf_profile.h"
#include "DStarRX.h"
#include "DStarTX.h"
#include "DMRDMORX.h"
#include "DMRDMOTX.h"
#include "YSFRX.h"
#include "YSFTX.h"
#include "P25RX.h"
#include "P25TX.h"
#include "NXDNRX.h"
#include "NXDNTX.h"
#include "M17RX.h"
#include "M17TX.h"
#include "POCSAGTX.h"
#if (defined(STOCK_DMR_RX_DIAGNOSTIC) || defined(P25_NXDN_M17_RX_DIAGNOSTIC)) && !defined(RX_ONLY_LAB)
#error The RF receive diagnostic requires the receive-only protocol handler
#endif
#ifdef __AVR__
inline void* operator new(size_t, void* p) { return p; }
#else
#include <new>
#endif
#ifdef TX_BENCH_MODE
constexpr uint8_t benchMode=TX_BENCH_MODE;
#else
constexpr uint8_t benchMode=0;
#endif
constexpr bool buildsMode(uint8_t m){return !benchMode||benchMode==m;}
#define MAX2(a,b) ((a)>(b)?(a):(b))
#define MAX6(a,b,c,d,e,f) MAX2(MAX2(MAX2(a,b),MAX2(c,d)),MAX2(e,f))
constexpr size_t rs=MAX6(sizeof(CDStarRX),sizeof(CDMRDMORX),sizeof(CYSFRX),sizeof(CP25RX),sizeof(CNXDNRX),sizeof(CM17RX));
constexpr size_t ts=MAX2(MAX6(sizeof(CDStarTX),sizeof(CDMRDMOTX),sizeof(CYSFTX),sizeof(CP25TX),sizeof(CNXDNTX),sizeof(CM17TX)),sizeof(CPOCSAGTX));
alignas(CDStarRX) alignas(CDMRDMORX) alignas(CYSFRX) alignas(CP25RX) alignas(CNXDNRX) alignas(CM17RX) static uint8_t rx[rs];
#ifndef RX_ONLY_LAB
alignas(CDStarTX) alignas(CDMRDMOTX) alignas(CYSFTX) alignas(CP25TX) alignas(CNXDNTX) alignas(CM17TX) alignas(CPOCSAGTX) static uint8_t tx[ts];
#endif
#define R(T) (*reinterpret_cast<T*>(rx))
#define T(TY) (*reinterpret_cast<TY*>(tx))
static uint8_t mode=0, enabled=0, delay=0, color=0;
static uint8_t txLevels[7]={128,128,128,128,128,128,128}, rfPower=255;
static uint16_t rfGeneration=0;
static bool configured=false, freqSet=false, decoded=false, scanning=false, lowYSF=false, invertRX=false, invertTX=false;
static uint32_t rxHz,txHz,bitCount;
static uint32_t rxReg,txReg;
// POCSAG (mode 6) transmits on its own frequency; pocReg 0 means unusable.
static uint32_t pocHz,pocReg;
static uint8_t input[255],pos=0,len=0;
// Host protocol, latched by the first valid frame until reset, as stock
// HR3.26 does (0x4294-0x436A): 0 none yet, 1 MMDVM (0xE0), 2 DV-RPTR (0xD0).
static uint8_t proto=0;
static bool dvFrame=false;
uint8_t modemProtocol(){return proto;}
#define DVMEGA_VERSION "3.28"
#ifndef GITVERSION
#define GITVERSION "0000000"
#endif
#ifndef GITDATE
#define GITDATE "00000000"
#endif
#ifdef HOST_WATCHDOG_TRANSPORT
void transportStatusPoll();
#endif
#ifdef RX_GPIO_EXPERIMENT
void transportDiagnostics();
#endif
#ifdef TX_BENCH_MODE
bool transportArmBenchTX();
void transportCountBenchFrame();
#endif

bool m_tx; uint32_t m_modeTimerCnt; TestIO io; TestSerial serial;
// The bit sink only counts bits. It cannot energize a transmitter.
void TestIO::setDecode(bool b){decoded=b;}
#ifdef TX_CLOCK_LAB
uint16_t transportSpace();
void transportWrite(bool);
bool transportBusy();
bool transportAccepting();
bool transportClaimData();
bool transportReleaseData();
#endif
uint16_t TestIO::getSpace() const{
#ifdef TX_CLOCK_LAB
 return transportSpace();
#else
 return 64;
#endif
}
void TestIO::write(uint8_t* bits,uint16_t n){m_tx=true;bitCount+=n;
#ifdef TX_CLOCK_LAB
 for(uint16_t i=0;i<n;i++)transportWrite(bits[i]!=0);
#else
 (void)bits;
#endif
}
uint32_t modemBits(){return bitCount;}
uint32_t modemRxHz(){return mode==6?pocHz:rxHz;}
uint32_t modemTxHz(){return txHz;}
uint32_t modemRxReg(){return rxReg;}
uint32_t modemTxReg(){return mode==6?pocReg:txReg;}
static void emit(uint8_t cmd,const uint8_t* p,uint8_t n){modemOutput(0xe0);modemOutput(n+3);modemOutput(cmd);for(uint8_t i=0;i<n;i++)modemOutput(p[i]);}
// DV-RPTR frames (stock HR3.26 0x2738): D0 len 00 payload crcHi crcLo, with
// CRC-16 poly 0x1021, init 0, not reflected, over D0 to the end of payload.
static uint16_t dvCrc;
static uint8_t dvSid,dvFc;
static bool dvStream;
static void dvByte(uint8_t b){modemOutput(b);dvCrc^=uint16_t(b)<<8;for(uint8_t i=0;i<8;i++)dvCrc=(dvCrc&0x8000)?uint16_t((dvCrc<<1)^0x1021):uint16_t(dvCrc<<1);}
static void dvBytes(const uint8_t* p,uint8_t n){while(n--)dvByte(*p++);}
static void dvBegin(uint8_t n,uint8_t cmd){dvCrc=0;dvByte(0xd0);dvByte(n);dvByte(0);dvByte(cmd);}
static void dvEnd(){uint16_t c=dvCrc;modemOutput(c>>8);modemOutput(uint8_t(c));}
static void dvEOT(){dvStream=false;dvBegin(3,0x1a);dvByte(dvSid);dvByte(dvFc);dvEnd();}
void TestSerial::writeDStarHeader(const uint8_t* p,uint8_t n){
 if(proto!=2){emit(0x10,p,n);return;}
 // D0 2F 00 17 sid fc 00 00, the 41 header bytes, then a zero byte.
 ++dvSid;dvFc=0;dvStream=true;dvBegin(0x2f,0x17);dvByte(dvSid);dvByte(0);dvByte(0);dvByte(0);dvBytes(p,41);dvByte(0);dvEnd();
}
void TestSerial::writeDStarData(const uint8_t* p,uint8_t n){
 if(proto!=2){emit(0x11,p,n);return;}
 // A stream joined without its header still gets a new stream id.
 if(!dvStream){++dvSid;dvStream=true;}
 // Frame counter 0..20, 0 on the frame carrying the data sync.
 if(p[9]==0x55&&p[10]==0x2d&&p[11]==0x16)dvFc=0;else if(++dvFc>20)dvFc=0;
 dvBegin(0x13,0x19);dvByte(dvSid);dvByte(dvFc);dvByte(0xe8);dvByte(3);dvBytes(p,12);dvByte(0);dvByte(0);dvEnd();
}
// Stock reports both an end of transmission and a lost stream as EOT.
void TestSerial::writeDStarLost(){if(proto==2)dvEOT();else emit(0x12,nullptr,0);}
void TestSerial::writeDStarEOT(){if(proto==2)dvEOT();else emit(0x13,nullptr,0);}
#define DATA(name,cmd) void TestSerial::name(const uint8_t* p,uint8_t n){emit(cmd,p,n);}
DATA(writeYSFData,0x20) DATA(writeP25Hdr,0x30) DATA(writeP25Ldu,0x31) DATA(writeNXDNData,0x40) DATA(writeM17LinkSetup,0x45) DATA(writeM17Stream,0x46) DATA(writeM17Packet,0x47)
#define LOST(name,cmd) void TestSerial::name(){emit(cmd,nullptr,0);}
LOST(writeYSFLost,0x21) LOST(writeP25Lost,0x32) LOST(writeNXDNLost,0x41) LOST(writeM17EOT,0x49) LOST(writeM17Lost,0x48)
void TestSerial::writeDMRData(bool slot2,const uint8_t* p,uint8_t n){emit(slot2?0x1a:0x18,p,n);} void TestSerial::writeDMRLost(bool slot2){emit(slot2?0x1b:0x19,nullptr,0);}
static uint8_t mask(uint8_t m){return (m>=1&&m<=7)?uint8_t(1U<<(m-1)):0;}
static bool allowed(uint8_t m,uint8_t e){return m==0||(mask(m)&e)!=0;}
static bool pending(){
#ifdef RX_ONLY_LAB
 return false;
#else
 switch(mode){case 1:return buildsMode(1)&&T(CDStarTX).pending();case 2:return buildsMode(2)&&T(CDMRDMOTX).pending();case 3:return buildsMode(3)&&T(CYSFTX).pending();case 4:return buildsMode(4)&&T(CP25TX).pending();case 5:return buildsMode(5)&&T(CNXDNTX).pending();case 6:return buildsMode(6)&&T(CPOCSAGTX).pending();case 7:return buildsMode(7)&&T(CM17TX).pending();default:return false;}
#endif
}
#ifdef RX_ONLY_LAB
#define INIT(RX,TX) new(rx) RX();R(RX).reset()
#else
#define INIT(RX,TX) new(rx) RX();new(tx) TX();R(RX).reset();T(TX).setTXDelay(delay)
#endif
bool modemTxPending(){return pending();}
static bool txBusy(){return pending()||m_tx;}
static void select(uint8_t m){++rfGeneration;scanning=false;mode=m;m_tx=false;decoded=false;m_modeTimerCnt=0;switch(m){case 1: if(buildsMode(1)){INIT(CDStarRX,CDStarTX);}break;case 2: if(buildsMode(2)){INIT(CDMRDMORX,CDMRDMOTX);R(CDMRDMORX).setColorCode(color);}break;case 3: if(buildsMode(3)){INIT(CYSFRX,CYSFTX);}break;case 4: if(buildsMode(4)){INIT(CP25RX,CP25TX);}break;case 5: if(buildsMode(5)){INIT(CNXDNRX,CNXDNTX);}break;case 7: if(buildsMode(7)){INIT(CM17RX,CM17TX);}break;
#ifndef RX_ONLY_LAB
 case 6: if(buildsMode(6)){new(tx) CPOCSAGTX();T(CPOCSAGTX).setTXDelay(delay);}break;
#endif
 }}
uint8_t modemActiveMode(){return mode;}
uint16_t modemRFGeneration(){return rfGeneration;}
bool modemRxReady(){return configured&&freqSet&&mode!=0;}
uint8_t modemHostMode(){return scanning&&!decoded?0:mode;}
bool modemDecoded(){return decoded;}
bool modemCanScan(){return configured&&freqSet&&!decoded&&!pending()&&!m_tx&&(mode==0||scanning);}
uint8_t modemEnabled(){return enabled;}
bool modemLowYSF(){return lowYSF;}
bool modemInvertRX(){return invertRX;}
bool modemInvertTX(){return invertTX;}
uint8_t modemTxLevel(){return mode>=1&&mode<=7?txLevels[mode-1]:0;}
uint8_t modemRFPower(){return rfPower;}
bool modemScanSelect(uint8_t m){if(!modemCanScan()||!m||!allowed(m,enabled))return false;select(m);scanning=true;return true;}
// Report a stream being received as lost, before the receiver is reset.
static void lost(){if(decoded){switch(mode){case 1:serial.writeDStarLost();break;case 2:serial.writeDMRLost(true);break;case 3:serial.writeYSFLost();break;case 4:serial.writeP25Lost();break;case 5:serial.writeNXDNLost();break;case 7:serial.writeM17Lost();break;}}}
void modemRxReset(){bool was=scanning;uint8_t m=mode; if(!pending()&&!m_tx){lost();select(m);scanning=was;}}
void modemTick(){
#ifndef RX_ONLY_LAB
 switch(mode){case 1:if(buildsMode(1))T(CDStarTX).process();break;case 2:if(buildsMode(2))T(CDMRDMOTX).process();break;case 3:if(buildsMode(3))T(CYSFTX).process();break;case 4:if(buildsMode(4))T(CP25TX).process();break;case 5:if(buildsMode(5))T(CNXDNTX).process();break;case 6:if(buildsMode(6))T(CPOCSAGTX).process();break;case 7:if(buildsMode(7))T(CM17TX).process();break;}if(!pending()
#ifdef TX_CLOCK_LAB
 &&!transportBusy()
#endif
 ){m_tx=false;
 // POCSAG has no receiver: once the pages are sent, back to idle and the
 // voice frequency.
 if(mode==6)select(0);}
#endif
}
void modemTxAbort(){bool was=scanning;uint8_t m=mode;select(m);scanning=was;}
// A DV-RPTR host may not poll; losing its lease aborts any TX but keeps
// D-Star receive running, as stock has no host lease at all.
void modemHostLost(){select(proto==2?1:0);modemResetParser();}
void modemRxBit(bool b){if(m_tx)return;switch(mode){case 1:if(buildsMode(1))R(CDStarRX).databit(b);break;case 2:if(buildsMode(2))R(CDMRDMORX).databit(b);break;case 3:if(buildsMode(3))R(CYSFRX).databit(b);break;case 4:if(buildsMode(4))R(CP25RX).databit(b);break;case 5:if(buildsMode(5))R(CNXDNRX).databit(b);break;case 7:if(buildsMode(7))R(CM17RX).databit(b);break;}}
static uint8_t space(uint8_t m){
#ifdef RX_ONLY_LAB
 (void)m;return 0;
#else
#ifdef TX_CLOCK_LAB
if(!transportAccepting())return 0;
#endif
if(!(enabled&mask(m))||!configured||!freqSet||(m==6&&!pocReg))return 0;
if(modemHostMode()!=0&&mode!=m)return 0;
if(modemHostMode()==0){switch(m){case 1:return 10;case 2:return 12;case 3:return 4;case 4:return 3;case 5:case 7:return 9;case 6:return CSerialRB::DEFAULT_CAPACITY/CPOCSAGTX::BATCH_BYTES;}}switch(m){case 1:return T(CDStarTX).getSpace();case 2:return T(CDMRDMOTX).getSpace();case 3:return T(CYSFTX).getSpace();case 4:return T(CP25TX).getSpace();case 5:return T(CNXDNTX).getSpace();case 6:return T(CPOCSAGTX).getSpace();case 7:return T(CM17TX).getSpace();}return 0;
#endif
}
static void status(){
#ifdef HOST_WATCHDOG_TRANSPORT
 transportStatusPoll();
#endif
 uint8_t p[11]={uint8_t((enabled&0x3f)|((enabled&0x40)?0x80:0)),modemHostMode(),uint8_t(m_tx),space(1),0,space(2),space(3),space(4),space(5),space(6),space(7)};emit(1,p,11);}
static void version(){
#if defined(MULTIMODE_BENCH)
 static const char desc[] PROGMEM="MMDVM_HS DVMEGA HR3.27-MM MULTIMODE BENCH";
#elif defined(MULTIMODE_HOST)
 // MMDVM_HS-style, as MMDVMCal and Pi-Star MCP expect of an MMDVM_HS hotspot.
 // Not "DVMEGA..." first: hosts send that prefix the stock 12-byte SET_FREQ.
 static const char desc[] PROGMEM="MMDVM_HS-HR" DVMEGA_VERSION " " GITDATE " DV-Mega FW by WG5EEK GitID #" GITVERSION;
#elif defined(DMR_LIVE_BENCH)
 static const char desc[] PROGMEM="MMDVM_HS DVMEGA HR3.27-MM DMR LIVE BENCH";
#elif defined(TX_BENCH_MODE) && TX_BENCH_MODE==2
 static const char desc[] PROGMEM="MMDVM_HS DVMEGA HR3.27-MM DMR TX BENCH";
#elif defined(M17_LIVE_BENCH)
 static const char desc[] PROGMEM="MMDVM_HS DVMEGA HR3.27-MM M17 LIVE BENCH";
#elif defined(YSF_LIVE_BENCH)
 static const char desc[] PROGMEM="MMDVM_HS DVMEGA HR3.27-MM YSF LIVE BENCH";
#elif defined(DSTAR_LIVE_BENCH)
 static const char desc[] PROGMEM="MMDVM_HS DVMEGA HR3.27-MM D-STAR LIVE BENCH";
#elif defined(NXDN_LIVE_BENCH)
 static const char desc[] PROGMEM="MMDVM_HS DVMEGA HR3.27-MM NXDN LIVE BENCH";
#elif defined(P25_LIVE_BENCH)
 static const char desc[] PROGMEM="MMDVM_HS DVMEGA HR3.27-MM P25 LIVE BENCH";
#elif defined(TX_BENCH_MODE) && TX_BENCH_MODE==4
 static const char desc[] PROGMEM="MMDVM_HS DVMEGA HR3.27-MM P25 TX BENCH";
#elif defined(STOCK_DMR_RX_DIAGNOSTIC)
 static const char desc[] PROGMEM="MMDVM_HS DVMEGA HR3.27-MM DMR RX DIAG";
#elif defined(P25_NXDN_M17_RX_DIAGNOSTIC)
 static const char desc[] PROGMEM="MMDVM_HS DVMEGA HR3.27-MM P25 NXDN M17 RX DIAG";
#elif defined(UART_ONLY_DIAGNOSTIC)
 static const char desc[] PROGMEM="MMDVM_HS DVMEGA HR3.27-MM UART DIAG";
#else
 static const char desc[] PROGMEM="MMDVM_HS AVR LAB - NOT FOR FLASH";
#endif
 modemOutput(0xe0);modemOutput(sizeof(desc)+3);modemOutput(0);modemOutput(1);
 for(uint8_t i=0;i<sizeof(desc)-1;i++)modemOutput(pgm_read_byte(desc+i));
}
static void ack(uint8_t c,uint8_t e){uint8_t p[2]={c,e};emit(e?0x7f:0x70,p,e?2:1);}
static uint32_t le(const uint8_t*p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
// MMDVMHost has sent shorter SET_CONFIG frames over the years (17 payload
// bytes in 2018); the layout up to the colour code is unchanged since. Missing
// TX levels default to 128, as the stock firmware ignores them altogether.
// MMDVMCal starts in its calibration states 99 and then 98 (flagged duplex)
// before its BER tests, which are ordinary simplex modes; both are taken as
// idle. Its other calibration states need transmit patterns this firmware
// does not have. Pi-Star MCP re-sends the config and frequency at each step
// of a BER sweep while the radio transmits, so neither waits for a received
// stream to end; it is reported lost.
// SET_MODE. MMDVMHost selects POCSAG (6) before each page and idle when its
// mode hang ends, which can be while pages are still going out. As MMDVM_HS,
// both are accepted: the data command starts POCSAG, and queued pages finish
// before the modem returns to idle by itself.
static uint8_t setMode(const uint8_t*p,uint8_t n){uint8_t m=p[0];
 if(n!=1||!configured||!allowed(m,enabled)||(m==6&&!pocReg))return 4;
 if(mode==6&&(m==0||m==6))return 0;
 if(m!=mode||m==6){if(txBusy()||decoded)return 5;if(m==6){if(modemHostMode())select(0);}else select(m);}
 else if(m)scanning=false;
 return 0;}
static uint8_t config(const uint8_t*p,uint8_t n){bool c=n>3&&(p[3]==98||p[3]==99);if(n<7||p[2]>50||p[6]>15||(p[1]&~0x7f)||(!c&&(p[3]==6||!allowed(p[3],p[1]))))return 4;if(!c&&!(p[0]&0x80))return 6;if(txBusy())return 5;lost();
#if defined(TX_BENCH_MODE) && TX_BENCH_MODE != 0
 if(p[3]!=0&&p[3]!=benchMode)return 4;
 enabled=p[1]&mask(benchMode);
 delay=benchMode==2?0:p[2];
#else
 enabled=p[1];delay=p[2];
#endif
 static const uint8_t at[7]={9,10,11,12,15,17,21};
 color=p[6];lowYSF=p[0]&8;invertRX=p[0]&1;invertTX=p[0]&2;for(uint8_t i=0;i<7;i++)txLevels[i]=n>at[i]?p[at[i]]:128;configured=true;select(c?0:p[3]);return 0;}
// RX and TX may differ, as stock allows: MMDVMHost applies RXOffset and
// TXOffset separately. Each must be in the UHF chip's range.
static uint8_t tune(uint32_t r,uint32_t t){uint32_t rr,tr;if(!uhfReg0(r,true,rr)||!uhfReg0(t,false,tr))return 4;if(txBusy())return 5;rxHz=r;txHz=t;rxReg=rr;txReg=tr;freqSet=true;modemRxReset();return 0;}
// Byte 0 selects the form. 0: frequencies, with the RF power in byte 9 if
// present (a 9-byte legacy frame leaves the power unchanged, as stock).
// 1: the stock power command E0 0C 04 01 PP (changelog 3.14, for BlueDV);
// PP is the ADF7021 power code 1..63, kept here as the host's 0..255 scale.
static uint8_t freq(const uint8_t*p,uint8_t n){
 if(n>=2&&p[0]==1){uint8_t v=p[1];if(v<1)v=1;if(v>63)v=63;rfPower=uint8_t(v<<2);return 0;}
 if(n<9||p[0]!=0)return 4;
 uint8_t e=tune(le(p+1),le(p+5));
 if(e)return e;
 if(n>=10)rfPower=p[9];
 // POCSAG frequency in bytes 10-13, else the TX frequency (MMDVM_HS). One
 // the DVMEGA cannot tune only disables POCSAG, so the voice modes still work.
 pocHz=n>=14?le(p+10):txHz;
 if(!uhfReg0(pocHz,false,pocReg))pocReg=0;
 return 0;}
#ifndef RX_ONLY_LAB
static uint8_t modeFor(uint8_t c){switch(c){case 0x10:case 0x11:case 0x13:return 1;case 0x18:case 0x1a:return 2;case 0x20:return 3;case 0x30:case 0x31:return 4;case 0x40:return 5;case 0x45:case 0x46:case 0x47:case 0x49:return 7;case 0x50:return 6;default:return 0;}}

static uint8_t data(uint8_t c,const uint8_t*p,uint8_t n){
#ifdef TX_CLOCK_LAB
 if(!transportAccepting())return 5;
#endif
 uint8_t m=modeFor(c);if(!m||!configured||!freqSet||!allowed(m,enabled)||(modemHostMode()&&mode!=m)||decoded||(m==6&&!pocReg))return 2;if(c==0x18)return 2;
#ifdef TX_CLOCK_LAB
 if(!transportClaimData())return 5;
#endif
 bool idle=modemHostMode()==0;if(idle)select(m);uint8_t e=2;switch(m){case 1:if(buildsMode(1))e=c==0x10?T(CDStarTX).writeHeader(p,n):c==0x11?T(CDStarTX).writeData(p,n):n?4:T(CDStarTX).writeEOT();break;case 2:if(buildsMode(2))e=T(CDMRDMOTX).writeData(p,n);break;case 3:if(buildsMode(3))e=T(CYSFTX).writeData(p,n);break;case 4:if(buildsMode(4))e=T(CP25TX).writeData(p,n);break;case 5:if(buildsMode(5))e=T(CNXDNTX).writeData(p,n);break;case 6:if(buildsMode(6))e=T(CPOCSAGTX).writeData(p,n);break;case 7:if(buildsMode(7))e=T(CM17TX).writeData(p,n);break;}if(e&&idle)select(0);
#ifdef TX_BENCH_MODE
 if(!e)transportCountBenchFrame();
#endif
#ifdef TX_CLOCK_LAB
 if(!transportReleaseData())return 5;
#endif
 return e;}
#endif
static void dispatch(){uint8_t c=input[2],n=len-3;const uint8_t*p=input+3;uint8_t e=0;switch(c){case 0:if(n)ack(c,4);else version();return;case 1:if(n)ack(c,4);else status();return;case 2:e=config(p,n);break;case 3:e=setMode(p,n);break;case 4:e=freq(p,n);break;case 0x90:case 0x91:return;
#ifdef RX_GPIO_EXPERIMENT
 case RX_DIAGNOSTICS_COMMAND:if(n)ack(c,4);else transportDiagnostics();return;
#endif
#ifdef TX_BENCH_MODE
 case 0xD1:e=n?4:transportArmBenchTX()?0:5;break;
#endif
 default:
#ifdef RX_ONLY_LAB
 e=2;
#else
 e=data(c,p,n);
#endif
 if(e)ack(c,e);
 return;}ack(c,e);}
#ifndef RX_ONLY_LAB
// DV-RPTR (V1 style) host protocol, D-Star only, as stock HR3.26 speaks it
// (0x439A-0x45AC). Frames are D0 lenLo lenHi cmd ..., lenLo+5 bytes in all
// with a trailing CRC that stock does not check (nor do we). Offsets below
// are from the D0 byte. Stock identifiers are kept for host compatibility.
static uint8_t dvTxFrames;
static void dvLatch(){
 // Stock boots in D-Star on 435.000 MHz and ignores the host's inversion,
 // delay and levels. Polarity here is the on-air-verified WPSD D-Star setup
 // (RXInvert=0, TXInvert=1); delay 33 gives about the stock 0.58 s lead-in.
 proto=2;configured=true;enabled=1;delay=33;color=0;lowYSF=false;invertRX=false;invertTX=true;
 if(!freqSet)tune(435000000UL,435000000UL);
 select(1);
}
static void dvDispatch(){
 uint8_t n=input[1],c=input[3];
 if(proto!=2){if(n==1&&c==0x11&&input[2]==0&&input[4]==0&&input[5]==0x0b)dvLatch();else return;}
 // Every frame from a latched DV-RPTR host renews the host lease.
#ifdef HOST_WATCHDOG_TRANSPORT
 transportStatusPoll();
#endif
 if(mode!=1&&!txBusy()&&!decoded)select(1);
 switch(c){
 case 0x10:
  if(n==2){dvBegin(2,0x90);dvByte(6);dvEnd();}
  else if(n==1){bool busy=txBusy();uint8_t used=uint8_t(CSerialRB::DEFAULT_CAPACITY/(DSTAR_DATA_LENGTH_BYTES+1U)-T(CDStarTX).getSpace());
   dvBegin(8,0x90);dvByte(0x47);dvByte(uint8_t((decoded?1:0)|(busy?2:0)));dvByte(busy?5:1);dvByte(0x15);dvByte(0xfc);dvByte(uint8_t(used*12U));dvByte(dvTxFrames);dvEnd();}
  return;
 case 0x11:{static const char id[] PROGMEM="DV-MEGA R3.26A";dvBegin(0x11,0x91);dvByte(0x61);dvByte(0x32);for(uint8_t i=0;i<sizeof(id)-1;i++)dvByte(pgm_read_byte(id+i));dvEnd();return;}
 case 0x12:dvBegin(5,0x92);dvByte(0x13);dvByte(0x09);dvByte(0x10);dvByte(0x01);dvEnd();return;
 case 0x14:if(len>=11&&input[4]==0xc1){uint32_t hz=le(input+7);tune(hz,hz);}dvBegin(2,0x94);dvByte(6);dvEnd();return;
 case 0x17:if(len>=50){dvTxFrames=0;data(0x10,input+7,DSTAR_HEADER_LENGTH_BYTES);}return;
 case 0x19:if(len>=22&&!data(0x11,input+8,DSTAR_DATA_LENGTH_BYTES))++dvTxFrames;return;
 case 0x1a:data(0x13,nullptr,0);return;
 default:return; // 0x16 START and anything else: no reply, as stock
 }
}
#endif
void modemResetParser(){pos=0;len=0;}
void modemFeed(uint8_t b){
 if(!pos){
  if(b==0xe0&&proto!=2)dvFrame=false;
#ifndef RX_ONLY_LAB
  else if(b==0xd0&&proto!=1)dvFrame=true;
#endif
  else return;
  input[0]=b;pos=1;return;
 }
 if(dvFrame){
  input[pos++]=b;
  if(pos==2){if(!b||b>250){modemResetParser();return;}len=uint8_t(b+5);return;}
#ifndef RX_ONLY_LAB
  if(pos==len){dvDispatch();modemResetParser();}
#endif
  return;
 }
 if(pos==1){if(b<3){modemResetParser();return;}len=b;input[1]=b;pos=2;return;}input[pos++]=b;if(pos==len){proto=1;dispatch();modemResetParser();}}
