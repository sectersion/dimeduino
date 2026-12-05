#include "ch32v003_swio.h"
#include "config.h"
#include <Arduino.h>

#define REG_DEBUG_INTF_CTRL 0x10
#define REG_DEBUG_ADDR      0x11
#define REG_DEBUG_DATA      0x12
#define REG_DEBUG_STAT      0x13
#define REG_CHIP_ID         0x1C

static void swio_low() {
  pinMode(PIN_SWIO, OUTPUT);
  digitalWrite(PIN_SWIO, LOW);
}

static void swio_hi() {
  pinMode(PIN_SWIO, INPUT_PULLUP);
}

void swio_init() {
  pinMode(PIN_SWIO, INPUT_PULLUP);
  if (PIN_NRST >= 0) {
    pinMode(PIN_NRST, OUTPUT);
    digitalWrite(PIN_NRST, HIGH);
  }
  if (PIN_TGT_PWR >= 0) {
    pinMode(PIN_TGT_PWR, OUTPUT);
    digitalWrite(PIN_TGT_PWR, HIGH);
  }
}

void swio_target_power(bool on) {
  if (PIN_TGT_PWR >= 0) digitalWrite(PIN_TGT_PWR, on ? HIGH : LOW);
  delay(50);
}

void swio_enter_progmode() {
  noInterrupts();
  swio_low();
  interrupts();
  delay(120);
  noInterrupts();
  swio_hi();
  delayMicroseconds(SWIO_T_DISCHARGE_US);
  uint8_t wake[] = {0x5A, 0xA5, 0x03};
  for (unsigned i = 0; i < sizeof(wake); i++) swio_write_byte(wake[i]);
  interrupts();
  delay(5);
}

void swio_exit_progmode(bool run) {
  (void)run;
  swio_hi();
  if (PIN_NRST >= 0) digitalWrite(PIN_NRST, HIGH);
  delay(10);
}

void swio_write_bit(int bit) {
  swio_low();
  if (bit) delayMicroseconds(1);
  else delayMicroseconds(SWIO_T_BIT_US);
  swio_hi();
  delayMicroseconds(SWIO_T_BIT_US);
}

int swio_read_bit() {
  int v;
  swio_low();
  delayMicroseconds(1);
  swio_hi();
  delayMicroseconds(1);
  v = digitalRead(PIN_SWIO);
  delayMicroseconds(SWIO_T_BIT_US);
  return v;
}

void swio_write_byte(uint8_t b) {
  for (int i = 7; i >= 0; i--) swio_write_bit((b >> i) & 1);
}

uint8_t swio_read_byte() {
  uint8_t v = 0;
  for (int i = 7; i >= 0; i--) v |= (swio_read_bit() << i);
  return v;
}

static bool sdi_frame(bool write, uint8_t addr, uint32_t *data) {
  noInterrupts();
  swio_write_bit(0);
  for (int i = 6; i >= 0; i--) swio_write_bit((addr >> i) & 1);
  swio_write_bit(write ? 1 : 0);
  if (write) {
    for (int i = 31; i >= 0; i--) swio_write_bit((*data >> i) & 1);
  } else {
    uint32_t v = 0;
    for (int i = 31; i >= 0; i--) v |= (uint32_t)swio_read_bit() << i;
    *data = v;
  }
  swio_write_bit(1);
  interrupts();
  return true;
}

bool swio_write_reg(uint8_t addr, uint32_t data) {
  return sdi_frame(true, addr, &data);
}

bool swio_read_reg(uint8_t addr, uint32_t *data) {
  return sdi_frame(false, addr, data);
}

bool ch32_get_id(uint32_t *mcu_id, uint32_t *esig) {
  uint32_t v = 0;
  swio_enter_progmode();
  if (!swio_read_reg(REG_CHIP_ID, &v)) return false;
  if (mcu_id) *mcu_id = v;
  if (esig) *esig = 0;
  return true;
}

bool ch32_erase_all() {
  uint32_t s = 0;
  if (!swio_write_reg(REG_DEBUG_INTF_CTRL, 0x5AA50000u | 0x02)) return false;
  if (!swio_write_reg(REG_DEBUG_ADDR, 0x1FFFF700u)) return false;
  if (!swio_write_reg(REG_DEBUG_DATA, 0x5AA5A5A5u)) return false;
  delay(200);
  for (int i = 0; i < 50; i++) {
    swio_read_reg(REG_DEBUG_STAT, &s);
    if (!(s & 0x01)) return true;
    delay(20);
  }
  return false;
}

bool ch32_write_flash(uint32_t addr, const uint8_t *data, size_t len) {
  for (size_t off = 0; off < len;) {
    uint32_t a = addr + off;
    uint32_t w = 0xFFFFFFFFu;
    size_t n = 0;
    while (n < 4 && off + n < len) {
      w &= ~(0xFFu << (8 * n));
      w |= (uint32_t)data[off + n] << (8 * n);
      n++;
    }
    if (!swio_write_reg(REG_DEBUG_ADDR, a)) return false;
    if (!swio_write_reg(REG_DEBUG_DATA, w)) return false;
    off += n;
    if ((off % CH32V003_PAGE_SIZE) == 0) delay(3);
  }
  return true;
}

bool ch32_read_flash(uint32_t addr, uint8_t *data, size_t len) {
  for (size_t off = 0; off < len; off += 4) {
    uint32_t w = 0;
    if (!swio_write_reg(REG_DEBUG_ADDR, addr + off)) return false;
    if (!swio_read_reg(REG_DEBUG_DATA, &w)) return false;
    for (int i = 0; i < 4 && off + i < len; i++)
      data[off + i] = (w >> (8 * i)) & 0xFF;
  }
  return true;
}
