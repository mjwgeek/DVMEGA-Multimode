// SPDX-License-Identifier: GPL-2.0-or-later
// Compile-only sizing harness. No UART or RF; never flash this program.
#include "POCSAGTX.h"
bool m_tx; TestIO io;
volatile uint8_t input, result;
uint16_t TestIO::getSpace() const {return input;}
void TestIO::write(uint8_t* p,uint16_t n){while(n--)result=*p++; m_tx=true;}
CPOCSAGTX tx;
uint8_t batch[68];
int main(){for(;;){batch[0]=input;tx.setTXDelay(input);result=tx.writeData(batch,input);tx.process();result=tx.pending();result=tx.getSpace();}}
