// SPDX-License-Identifier: GPL-2.0-or-later
#include "POCSAGTX.h"
#include <cassert>
#include <cstdio>
#include <vector>

bool m_tx = false;
TestIO io;
static uint16_t budget;
static std::vector<uint8_t> emitted;
uint16_t TestIO::getSpace() const { return budget; }
void TestIO::write(uint8_t* data, uint16_t n) {
  assert(n <= budget);
  budget -= n;
  m_tx = true;
  for (uint16_t i = 0; i < n; ++i) emitted.push_back(data[i]);
}
static void pump(CPOCSAGTX& tx, uint16_t space) {
  unsigned calls = 0;
  while (tx.pending()) { budget = space; tx.process(); assert(++calls < 10000); }
}
static std::vector<uint8_t> bytes() {
  assert(emitted.size() % 8U == 0U);
  std::vector<uint8_t> out;
  for (size_t i = 0; i < emitted.size(); i += 8U) {
    uint8_t b = 0;
    for (unsigned j = 0; j < 8U; ++j) b = uint8_t((b << 1) | emitted[i+j]);
    out.push_back(b);
  }
  return out;
}
int main() {
  uint8_t batch[68] = {0x7C, 0xD2, 0x15, 0xD8};
  const uint8_t idle[] = {0x7A, 0x89, 0xC1, 0x97};
  for (unsigned i = 4; i < sizeof batch; ++i) batch[i] = idle[(i-4)%4];
  CPOCSAGTX tx;
  assert(!tx.pending() && tx.getSpace() == 6);
  assert(tx.writeData(batch, 67) == 4 && tx.writeData(batch, 69) == 4);
  assert(tx.writeData(batch, 68) == 0 && tx.writeData(batch, 68) == 0);
  budget = 7; tx.process(); assert(emitted.empty());
  pump(tx, 8);
  auto expected = std::vector<uint8_t>(72, 0xAA);
  expected.insert(expected.end(), batch, batch+68);
  expected.insert(expected.end(), batch, batch+68);
  assert(bytes() == expected && tx.getSpace() == 6);
  m_tx = false; emitted.clear(); tx.setTXDelay(50);
  assert(tx.writeData(batch, 68) == 0); pump(tx, 19);
  expected.assign(147, 0xAA); expected.insert(expected.end(), batch, batch+68);
  assert(bytes() == expected);
  m_tx = false; emitted.clear(); tx.setTXDelay(255);
  for (unsigned i = 0; i < 6; ++i) assert(tx.writeData(batch, 68) == 0);
  assert(tx.getSpace() == 0 && tx.writeData(batch, 68) == 5);
  pump(tx, 255);
  expected.assign(150, 0xAA);
  for (unsigned i = 0; i < 6; ++i) expected.insert(expected.end(), batch, batch+68);
  assert(bytes() == expected && tx.getSpace() == 6);
  std::printf("POCSAG TX tests passed; native encoder object %zu bytes\n", sizeof(CPOCSAGTX));
}
