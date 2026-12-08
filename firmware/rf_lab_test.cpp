#include "adf_rx_plan.h"
#include "rf_bit_queue.h"
#include "modem.h"
#ifndef __AVR__
#include <cassert>
#include <cstdio>
#include <initializer_list>
void modemOutput(uint8_t){}
int main(){uint32_t w[RX_PLAN_WORDS];const uint8_t modes[]={1,2,3,4,5,6,7};const uint8_t regs[]={1,3,4,6,5,0,2,14,9,10,11,12,13,15};unsigned long count=0;
 for(auto m:modes)for(bool low:{false,true})for(uint32_t hz=420000000;hz<=450000000;hz+=1000){assert(adfRxPlan(m,hz,low,w));for(int i=0;i<RX_PLAN_WORDS;i++)assert((w[i]&15)==regs[i]);assert(w[0]==(m==1?0x00575011UL:0x0047D011UL));assert((w[5]>>27)==3);assert(((w[5]>>4)&0x7fffff)==((uint64_t(hz-100000)*32768+3686400)/7372800));assert((w[6]&0x7ff80)==0);assert(w[13]==0x000e000f);count++;}
 assert(!adfRxPlan(0,433000000,false,w));assert(!adfRxPlan(8,433000000,false,w));assert(!adfRxPlan(5,419999999,false,w));assert(!adfRxPlan(5,450000001,false,w));printf("%lu complete RX register plans PASS\n",count);
 RxBitQueue q;bool b;for(int r=0;r<1000;r++){for(int i=0;i<255;i++)assert(q.push((i+r)&1));for(int i=0;i<255;i++){assert(q.pop(b));assert(b==bool((i+r)&1));}assert(!q.pop(b));}for(int i=0;i<255;i++)assert(q.push(i&1));assert(!q.push(0)&&q.failed());assert(!q.pop(b));q.reset();assert(q.push(true)&&q.pop(b)&&b);puts("255000 queued bits, wraparound, overflow and recovery PASS");}
#else
// Memory budget only; synthetic inputs, no RF GPIO or UART output.
volatile uint8_t sample,command;volatile uint32_t observation;static RxBitQueue q;
void modemOutput(uint8_t b){sample=b;}
int main(){for(;;){modemFeed(command);modemTick();if(sample&2)q.push(sample&1);bool b;if(q.pop(b))modemRxBit(b);if(q.failed())q.reset();uint32_t words[RX_PLAN_WORDS];if(adfRxPlan(command,modemRxHz(),sample&4,words))for(auto w:words)observation=w;observation=modemBits()^modemRxReg()^modemTxReg();}}
#endif
