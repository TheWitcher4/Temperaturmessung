#ifndef ONEWIRE_H    // Header-Guard Anfang
#define ONEWIRE_H

#include <stdint.h>
#include "stdbool.h"

#define MAX_SENSORS           4     // Maximale Anzahl an Sensoren, die wir speichern
#define ONEWIRE_PD0_LOW()         (GPIOD->BSRR = GPIO_BSRR_BR0)  // Setzt PD0 auf LOW
#define ONEWIRE_PD0_RELEASE()     (GPIOD->BSRR = GPIO_BSRR_BS0)  // Gibt PD0 frei (HIGH durch Pull-Up)
#define ONEWIRE_PD0_READ()        ((GPIOD->IDR & GPIO_IDR_IDR_0) ? 1 : 0) // Liest den aktuellen Zustand
#define OW_SEARCH_ROM 0xF0  // Der Standard-Befehl für die Suche

#define OW_READ_ROM 0x33
#define KEINSENSOR "Fehler: Kein Sensor am One Wire-Bus angeschlossen!\n"

#define OW_SKIP_ROM           0xCC  // Befehl: Überspringe ROM-ID (für Einzel-Sensor)
#define DS18B20_CONVERT_T     0x44  // Befehl: Temperaturmessung starten
#define DS18B20_READ_SCRATCH  0xBE  // Befehl: Zwischenspeicher auslesen

// 1-Wire ROM-Befehle
#define OW_MATCH_ROM          0x55  // Gezielte Ansprache eines bestimmten Sensors
#define DS18B20_CONVERT_T     0x44  // Temperaturmessung starten
#define DS18B20_READ_SCRATCH  0xBE  // Zwischenspeicher auslesen




typedef struct {
    uint8_t ROM_NO[8];          // Puffer für die gefundene 64-Bit ROM-Nummer
    uint8_t LastDiscrepancy;    // Bit-Position der letzten Verzweigung (1-64)
    uint8_t LastFamilyDiscrepancy; // Letzte Verzweigung innerhalb des Family-Codes
    bool LastDeviceFlag;        // Wird true, wenn das letzte Gerät gefunden wurde
} OW_SearchState;

void delay_us(uint16_t us);

uint8_t onewire_reset(void);

void onewire_write_bit(uint8_t bit);

uint8_t onewire_read_bit(void);

void onewire_write_byte(uint8_t byte);

uint8_t onewire_read_byte(void);

uint8_t onewire_crc8(const uint8_t *data, uint8_t len);

bool onewire_Search(OW_SearchState *state);

void delay_ms(uint32_t ms);

int crc_lesen();

double read_temperature(void);

int search_sensor(uint8_t *sensor_count, uint8_t sensor_ids[][8]);

int get_temp(uint8_t *sensor_count, uint8_t sensor_ids[][8]);

#endif