/* EEPROM shim with a RAM copy of the 1024 bytes (ATmega32u4). ab_save_put writes each change to the engine save area at the same offset. */
#ifndef EEPROM_H
#define EEPROM_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <avr/eeprom.h>
#define AB_EEPROM_SIZE 1024
extern uint8_t ab_eeprom_ram[AB_EEPROM_SIZE];
void ab_eeprom_write(unsigned off, const uint8_t *src, unsigned len);
struct EERef {
  unsigned idx;
  EERef(unsigned i) : idx(i) {}
  operator uint8_t() const { return idx < AB_EEPROM_SIZE ? ab_eeprom_ram[idx] : 0; }
  EERef &operator=(uint8_t v) { if (idx < AB_EEPROM_SIZE && ab_eeprom_ram[idx] != v) ab_eeprom_write(idx, &v, 1); return *this; }
  EERef &operator=(const EERef &r) { return *this = (uint8_t)r; }
  EERef &update(uint8_t v) { return *this = v; }
  EERef &operator+=(uint8_t v) { return *this = (uint8_t)(*this) + v; }
  EERef &operator++() { return *this += 1; }
};
struct EEPROMClass {
  uint8_t read(int i) { return (uint8_t)EERef(i); }
  void write(int i, uint8_t v) { EERef r(i); r = v; }
  void update(int i, uint8_t v) { EERef r(i); r = v; }
  EERef operator[](int i) { return EERef(i); }
  uint16_t length() { return AB_EEPROM_SIZE; }
  template <typename T> T &get(int i, T &t) { uint8_t *p = (uint8_t *)&t; for (unsigned k = 0; k < sizeof(T); k++) p[k] = read(i + k); return t; }
  template <typename T> const T &put(int i, const T &t) { const uint8_t *p = (const uint8_t *)&t; for (unsigned k = 0; k < sizeof(T); k++) update(i + k, p[k]); return t; }
};
extern EEPROMClass EEPROM;
#endif
