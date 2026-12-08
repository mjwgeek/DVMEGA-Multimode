#pragma once
#include <stdint.h>
#include "adf_rx_plan.h"
// RX-only candidate profile. No arbitrary register addresses, TX R0, PA bits,
// power-down test register or test DAC mode. Not a physical safety guarantee.
static inline bool rxPlanWord(uint8_t i,uint32_t w){
 switch(i){
 case 0:return w==0x00575011UL||w==0x0047D011UL;
 case 1:return (w&15)==3;
 case 2:return (w&15)==4;
 case 3:
#ifdef STOCK_DMR_RX_DIAGNOSTIC
  return w==0x05070E06UL;
#elif defined(P25_NXDN_M17_RX_DIAGNOSTIC) || defined(STOCK_DMR_RF_PROFILE)
  return w==0x05070E06UL||w==0x05070E16UL;
#else
  return w==0x05070E16UL;
#endif
 case 4:return w==0x000024F5UL;
 case 5:return (w&15)==0&&(w>>27)==3;
 case 6:return (w&15)==2&&!(w&0x0007FF80UL);
 case 7:return w==0x0000000EUL;
 case 8:return w==ADF_R9_GAIN;
 case 9:
#ifdef YSF_LIVE_BENCH
  return w==0x3296472AUL||w==0x049E472AUL;
#elif defined(DSTAR_LIVE_BENCH)
  return w==0x3296473AUL;
#elif defined(STOCK_DMR_RX_DIAGNOSTIC)
  return w==0x027E472AUL;
#elif defined(STOCK_DMR_RF_PROFILE)
  return w==0x027E472AUL||w==0x049E472AUL||w==0x3296473AUL||w==0x3296472AUL;
#elif defined(P25_NXDN_M17_RX_DIAGNOSTIC)
  return w==0x027E472AUL||w==0x049E472AUL||w==0x0C96473AUL;
#else
  return w==0x0C96473AUL||w==0x049E472AUL;
#endif
 case 10:return w==0x0000003BUL;
 case 11:return w==0x0000010CUL;
 case 12:return (w&15)==13;
 case 13:return w==0x000E000FUL;
 default:return false;
 }
}
static inline bool guardedRxPlan(const uint32_t (&w)[RX_PLAN_WORDS]){
 for(uint8_t i=0;i<RX_PLAN_WORDS;i++)if(!rxPlanWord(i,w[i]))return false;
 return true;
}
constexpr uint32_t PA_OFF_WORD=0x00000002UL;

// Bind the complete candidate to the requested mode, frequency and deviation
// profile, rather than trusting only register addresses. This is a software
// integrity check, not a claim that the candidate is electrically correct.
static inline bool guardedRxPlanFor(uint8_t mode,uint32_t hz,bool lowYSF,const uint32_t (&w)[RX_PLAN_WORDS]){
 if(!guardedRxPlan(w))return false;
 return adfRxPlanMatches(mode,hz,lowYSF,w);
}
