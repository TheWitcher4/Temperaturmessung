#include <stdint.h>
#include "stdbool.h"

typedef struct {
    uint8_t ROM_NO[8];          // Puffer für die gefundene 64-Bit ROM-Nummer
    uint8_t LastDiscrepancy;    // Bit-Position der letzten Verzweigung (1-64)
    uint8_t LastFamilyDiscrepancy; // Letzte Verzweigung innerhalb des Family-Codes
    bool LastDeviceFlag;        // Wird true, wenn das letzte Gerät gefunden wurde
} OW_SearchState;

void delay_us(uint8_t us);

uint8_t onewire_reset(void);

void onewire_write_bit(uint8_t bit);

uint8_t onewire_read_bit(void);

void onewire_write_byte(uint8_t byte);

uint8_t onewire_read_byte(void);

uint8_t onewire_crc8(const uint8_t *data, uint8_t len);

bool onewire_Search(OW_SearchState *state);