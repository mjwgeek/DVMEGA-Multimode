#pragma once
#include <stdint.h>
// Offline hybrid DVMEGA R=1 PLL and upstream mode profiles.
// No GPIO access here; not a validated physical configuration.
constexpr uint8_t RX_PLAN_WORDS=14;
// R9, receive gain: AGC off, lowest gain, LNA high linearity (MMDVM_HS
// AD7021_GAIN_LOW). A hotspot's radio is close and strong. Stock HR3.26 and
// MMDVM_HS's default use 0x000231E9 (AGC on, normal LNA).
constexpr uint32_t ADF_R9_GAIN=0x120631E9UL;
bool adfRxPlan(uint8_t mode,uint32_t hz,bool lowYSF,uint32_t (&out)[RX_PLAN_WORDS]);

bool adfRxPlanMatches(uint8_t mode,uint32_t hz,bool lowYSF,const uint32_t (&expected)[RX_PLAN_WORDS]);
