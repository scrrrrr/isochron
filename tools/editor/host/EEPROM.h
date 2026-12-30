// isochron – stand-in for the EEPROM memory to compile the engine on a computer
#pragma once
#include <stdint.h>

struct EEPROMStub {
  uint8_t mem[1080];
  uint8_t read(int addr) const { return mem[addr]; }
  void write(int addr, uint8_t v) { mem[addr] = v; ++writes; }
  int writes = 0;
};
extern EEPROMStub EEPROM;
