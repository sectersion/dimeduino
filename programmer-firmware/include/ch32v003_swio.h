#pragma once
#include <stddef.h>
#include <stdint.h>

void swio_init();
void swio_target_power(bool on);
void swio_enter_progmode();
void swio_exit_progmode(bool run);

void swio_write_bit(int bit);
int swio_read_bit();
void swio_write_byte(uint8_t b);
uint8_t swio_read_byte();

bool swio_write_reg(uint8_t addr, uint32_t data);
bool swio_read_reg(uint8_t addr, uint32_t *data);

bool ch32_erase_all();
bool ch32_write_flash(uint32_t addr, const uint8_t *data, size_t len);
bool ch32_read_flash(uint32_t addr, uint8_t *data, size_t len);
bool ch32_get_id(uint32_t *mcu_id, uint32_t *esig);
