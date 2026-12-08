#include "rf_tx_plan.h"
#include "rf_profile.h"
static bool isRXModulation(uint32_t r2){
 return (r2&15)==2&&!(r2&TX_PA_MASK);
}
// PA enable (DB7) and PA_BIAS (DB11-12): 0x31<<7 is 11 uA, 0x21<<7 is 9 uA.
static uint32_t paSettings(uint8_t power,bool lowBias=false){
 return (uint32_t(power)<<13)|(uint32_t(lowBias?0x21U:0x31U)<<7);
}
bool adfTxWords(uint32_t hz,uint32_t rxR2,uint8_t power,uint32_t& r0,uint32_t& r2){
 if(power>63||!isRXModulation(rxR2))return false;
 if(!uhfReg0(hz,false,r0))return false;
 r2=rxR2|paSettings(power);
 return true;
}

// Match host level scaling against the quantized R=1 nominal deviation.
// Explicit zero host power leaves PA disabled in the model.
bool adfTxHostR2(uint32_t rxR2,uint8_t level,uint8_t power,uint32_t& r2,bool lowBias){
 if(!isRXModulation(rxR2))return false;
 uint16_t base=(rxR2&TX_DEVIATION_MASK)>>19;
 uint16_t dev=uint16_t(base*uint32_t(level)/128U);
 if(dev>511)return false;
 r2=(rxR2&~TX_DEVIATION_MASK)|(uint32_t(dev)<<19);
 if(power)r2|=paSettings(power>>2,lowBias);
 return true;
}

bool adfTxHostWords(uint32_t hz,uint32_t rxR2,uint8_t level,uint8_t power,uint32_t& r0,uint32_t& r2,bool lowBias){
 uint32_t modulation;
 if(!adfTxHostR2(rxR2,level,power,modulation,lowBias)||!uhfReg0(hz,false,r0))return false;
 r2=modulation;
 return true;
}
