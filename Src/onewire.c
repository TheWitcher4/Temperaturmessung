#include "onewire.h"

#define ONEWIRE_PD0_LOW()         
#define ONEWIRE_PD0_RELEASE()     
#define ONEWIRE_PD0_READ()    0


/**
 * @brief Erzeugt einen Reset-Impuls und prüft auf die Anwesenheit eines Sensors
 * @return 1 wenn ein Sensor antwortet , 0 wenn kein Sensor auf dem Bus ist.
 */
uint8_t onewire_reset(void) 
{
    uint8_t presence = 0;

    // Bus für mindestens 480 us auf LOW ziehen 
    ONEWIRE_PD0_LOW();
    delay_us(480);

    // Bus freigeben und auf Pull-Up warten (ca. 15-60 us) 
    ONEWIRE_PD0_RELEASE();
    delay_us(70);

    // Sensor muss nun den Bus auf LOW ziehen 
    if (ONEWIRE_PD0_READ() == 0) 
    {
        presence = 1; 
    }

    // Den Rest des 480 us Zeitschlitzes abwarten 
    delay_us(410);

    return presence;
}

/**
 * @brief Schreibt ein einzelnes Bit auf den 1-Wire-Bus.
 * @param bit Das zu schreibende Bit (0 oder 1)
 */
void onewire_write_bit(uint8_t bit) 
{
    if (bit & 1) 
    {
        // Write 1 Slot: Kurz auf LOW ziehen, dann direkt wieder freigeben 
        ONEWIRE_PD0_LOW();
        delay_us(6);
        ONEWIRE_PD0_RELEASE();
        delay_us(64); // Rest des Slots abwarten
    } else 
    {
        // Write 0 Slot: Für die meiste Zeit des Slots auf LOW halten 
        ONEWIRE_PD0_LOW();
        delay_us(60);
        ONEWIRE_PD0_RELEASE();
        delay_us(10); // Erholungszeit
    }
}

/**
 * @brief Liest ein einzelnes Bit vom 1-Wire-Bus.
 * @return Das gelesene Bit (0 oder 1)
 */
uint8_t onewire_read_bit(void) 
{
    uint8_t bit = 0;

    // Read Slot initiieren: Bus kurz für 1-2 us auf LOW ziehen 
    ONEWIRE_PD0_LOW();
    delay_us(2);
    ONEWIRE_PD0_RELEASE();
    
    // Warten, bis der Sensor stabil geantwortet hat (Wert muss vor Ablauf von 15 us gelesen werden) 
    delay_us(10);

    // Wert einlesen
    if (ONEWIRE_PD0_READ()) 
    {
        bit = 1;
    }

    // Rest des 60 us Zeitschlitzes abwarten 
    delay_us(48);

    return bit;
}

/**
 * @brief Schreibt ein ganzes Byte auf den Bus (LSB zuerst).
 * @param byte Das zu schreibende Byte
 */
void onewire_write_byte(uint8_t byte) 
{
    for (uint8_t i = 0; i < 8; i++) 
    {
        onewire_write_bit(byte & 0x01);
        byte >>= 1; // Nächstes Bit vorbereiten
    }
}

/**
 * @brief Liest ein ganzes Byte vom Bus (LSB zuerst).
 * @return Das gelesene Byte
 */
uint8_t onewire_read_byte(void) 
{
    uint8_t byte = 0;

    for (uint8_t i = 0; i < 8; i++) 
    {
        byte >>= 1; // Schiebe das Byte nach rechts, um Platz für das neue MSB zu machen
        if (onewire_read_bit()) 
        {
            byte |= 0x80; // Wenn das gelesene Bit 1 war, setze das höchste Bit
        }
    }
    return byte;
}

/**
 * @brief Berechnet die 1-Wire CRC8 Prüfsumme (Polynom: X^8 + X^5 + X^4 + 1).
 * @param data Zeiger auf das Byte-Array
 * @param len Länge des Arrays
 * @return Die berechnete 8-Bit Prüfsumme
 */
uint8_t onewire_crc8(const uint8_t *data, uint8_t len) 
{
    uint8_t crc = 0;

    for (uint8_t i = 0; i < len; i++) 
    {
        uint8_t inbyte = data[i];
        for (uint8_t j = 0; j < 8; j++) 
        {
            // XOR-Logik entsprechend dem Schieberegister
            uint8_t mix = (crc ^ inbyte) & 0x01;
            crc >>= 1;
            if (mix) 
            {
                crc ^= 0x8C; // 0x8C ist die gespiegelte Darstellung des Polynoms (X^5 und X^4) 
            }
            inbyte >>= 1;
        }
    }
    return crc;
}