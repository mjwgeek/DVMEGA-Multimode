// Register profiles adapted from MMDVM_HS ADF7021.h/.cpp, GPL-2.0-or-later.
// Copyright Jonathan Naylor G4KLX, Jim McLaughlin KI6ZUM, Andy Uribe CA6JAU,
// Danilo DB4PLE; see LICENCE. Receive-only candidate, no hardware writes.
#include "Arduino.h"
#include "adf_rx_plan.h"
#include "rf_profile.h"
struct Profile {
 uint32_t r3, r4, r2, r10;
 uint16_t r13;
};
constexpr Profile profile(uint32_t r3,uint16_t disc,uint8_t post,uint8_t slicer,
                          uint8_t dev,bool wide,bool gmsk=false,bool invertTX=true){
 return {
  r3,
  uint32_t((gmsk?0x294UL:0x334UL)|(uint32_t(disc)<<10)|(uint32_t(post)<<20)|(wide?2UL<<30:0)),
  uint32_t(2UL|(gmsk?0x10UL:0x70UL|(invertTX?1UL<<29:0))|(uint32_t((dev+2U)/4U)<<19)),
  uint32_t(gmsk?0x0C96473AUL:0x049E472AUL),
  uint16_t(13U|(uint16_t(slicer)<<4))
 };
}
#if defined(STOCK_DMR_RX_DIAGNOSTIC) || defined(P25_NXDN_M17_RX_DIAGNOSTIC) || defined(STOCK_DMR_RF_PROFILE)
constexpr bool stockDMRProfile=true;
#else
constexpr bool stockDMRProfile=false;
#endif
#if defined(M17_LIVE_BENCH) || defined(MULTIMODE_BENCH) || defined(MULTIMODE_HOST)
constexpr bool m17InvertTX=false;
#else
constexpr bool m17InvertTX=true;
#endif
static const Profile profiles[] PROGMEM={
#if defined(DSTAR_LIVE_BENCH) || defined(STOCK_DMR_RF_PROFILE)
 {0x2A4CC093UL,0x0045C414UL,0x00500012UL,0x3296473AUL,0x000D}, // stock D-STAR
#else
 profile(0x2A4C4193,522,10,0,43,false,true), // D-STAR
#endif
 stockDMRProfile?Profile{0x364C80D3UL,0x81F6E834UL,0x00300072UL,0x027E472AUL,0x039D}:
                 profile(0x2A4C80D3,393,80,57,23,true), // DMR
#if defined(YSF_LIVE_BENCH) || defined(STOCK_DMR_RF_PROFILE)
 {0x2A4CC093UL,0x80781034UL,0x00400072UL,0x3296472AUL,0x03BD}, // stock YSF high
#else
 profile(0x2A4CC093,516,20,75,32,true), // YSF high
#endif
 profile(0x2A4C80D3,394,6,47,22,false,false,false), // P25: apply TXInvert in the ISR
 profile(0x2A4CC113,295,7,26,13,false,false,false), // NXDN: apply TXInvert in the ISR
 // POCSAG 1200 2FSK, TX only. MMDVM_HS 14.7456 MHz R3/R4 (DEMOD_CLK 7.3728 MHz,
 // CDR 192: 1200 bit/s); 4.5 kHz deviation (HS 160, /4 at R=1). No R2 data
 // inversion: TXInvert is applied in the ISR, as for DMR, P25 and NXDN.
 {0x2A4F0093UL,0x80165A84UL,0x01400002UL,0x049E472AUL,0x000D},
 profile(0x2A4CC093,590,7,59,28,true,false,m17InvertTX), // M17
 profile(0x2A4C80D3,393,20,38,16,true,false,false) // YSF Narrow: apply TXInvert in the ISR
};
static __attribute__((noinline)) bool planImpl(uint8_t mode,uint32_t hz,bool lowYSF,uint32_t* out,const uint32_t* expected){
#define WORD(i,v) do { const uint32_t value=(v); if(out)out[i]=value; else if(expected[i]!=value)return false; } while(0)
#ifdef STOCK_DMR_RX_DIAGNOSTIC
 if(mode!=2)return false;
#elif defined(P25_NXDN_M17_RX_DIAGNOSTIC)
 if(mode!=2&&mode!=4&&mode!=5&&mode!=7)return false;
#endif
 if(hz<420000000UL||hz>450000000UL||mode<1||mode>7)return false;
 uint8_t i=mode==3&&lowYSF?7:mode-1;
 Profile p;
#ifdef __AVR__
 memcpy_P(&p,&profiles[i],sizeof p);
#else
 p=profiles[i];
#endif
 // HR3.26 uses R=1, RF divide-by-two and the SPI data interface.
 uint32_t r0;
 if(!uhfReg0(hz,true,r0))return false;
 WORD(0,mode==1?0x00575011UL:0x0047D011UL);
 bool stockIF=stockDMRProfile&&mode==2;
#if defined(YSF_LIVE_BENCH) || defined(STOCK_DMR_RF_PROFILE)
 stockIF|=mode==3&&!lowYSF;
#endif
 WORD(1,p.r3);WORD(2,p.r4);WORD(3,stockIF?0x05070E06UL:0x05070E16UL);
 WORD(4,0x000024F5UL);WORD(5,r0);WORD(6,p.r2);WORD(7,0x0000000EUL);
 WORD(8,ADF_R9_GAIN);WORD(9,p.r10);WORD(10,0x0000003BUL);WORD(11,0x0000010CUL);
 WORD(12,p.r13);WORD(13,0x000E000FUL);
#undef WORD
 return true;
}

bool adfRxPlan(uint8_t mode,uint32_t hz,bool lowYSF,uint32_t (&out)[RX_PLAN_WORDS]){return planImpl(mode,hz,lowYSF,out,nullptr);}
bool adfRxPlanMatches(uint8_t mode,uint32_t hz,bool lowYSF,const uint32_t (&expected)[RX_PLAN_WORDS]){return planImpl(mode,hz,lowYSF,nullptr,expected);}
