#include <stdint.h>


void delay_us(uint8_t us);

uint8_t onewire_reset(void);

void onewire_write_bit(uint8_t bit);

uint8_t onewire_read_bit(void);

void onewire_write_byte(uint8_t byte);

uint8_t onewire_read_byte(void);

uint8_t onewire_crc8(const uint8_t *data, uint8_t len);