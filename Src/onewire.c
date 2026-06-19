#include "onewire.h"
#include "stdbool.h"

#define ONEWIRE_PD0_LOW()         
#define ONEWIRE_PD0_RELEASE()     
#define ONEWIRE_PD0_READ()    0
#define OW_SEARCH_ROM 0xF0  // Der Standard-Befehl für die Suche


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

bool onewire_Search(OW_SearchState *state) 
{
    uint8_t id_bit_number = 1;
    uint8_t last_zero = 0;
    uint8_t rom_byte_number = 0;
    bool id_bit, cmp_id_bit;
    bool search_direction;
    uint8_t rom_byte_mask = 1;
    bool search_result = false;

    // Wenn beim letzten Mal bereits das letzte Gerät gefunden wurde, Suche zurücksetzen
    if (state->LastDeviceFlag) 
    {
        return false;
    }

    // Bus-Reset durchführen
    if (!onewire_reset()) 
    {
        // Kein Gerät antwortet 
        state->LastDiscrepancy = 0;
        state->LastFamilyDiscrepancy = 0;
        state->LastDeviceFlag = false;
        return false;
    }

    // Den Suchbefehl (0xF0) an alle Geräte senden
    for (uint8_t i = 0; i < 8; i++) 
    {
        // Schreibt das Byte bitweise (LSB first)
        onewire_write_bit((OW_SEARCH_ROM >> i) & 0x01);
    }

    // Schleife über alle 64 Bits der ROM-Nummer
    do {
        // Die zwei Bits vom Bus lesen
        id_bit = onewire_read_bit();
        cmp_id_bit = onewire_read_bit();

        // Überprüfen, ob überhaupt noch Geräte antworten
        if (id_bit && cmp_id_bit) 
        {
            // Konflikt: 1 und 1 bedeutet, es ist kein Gerät mehr aktiv
            break; 
        } 
        else 
        {
            // Diskrepanz feststellen (0 und 0) -> Hier gibt es eine Verzweigung!
            if (!id_bit && !cmp_id_bit) {
                if (id_bit_number < state->LastDiscrepancy) 
                {
                    // Die letzten bekannten Abzweigung -> nimm denselben Pfad wie zuvor
                    search_direction = ((state->ROM_NO[rom_byte_number] & rom_byte_mask) > 0);
                } 
                else if (id_bit_number == state->LastDiscrepancy) 
                {
                    // Letzten Abzweigung -> dieses Mal die '1'
                    search_direction = true;
                } 
                else 
                {
                    // hinter der letzten Abzweigung -> standardmäßig '0' wählen
                    search_direction = false;
                }

                // Wenn die Richtung '0' war, merke Bit-Position als neue Abzweigung
                if (!search_direction) 
                {
                    last_zero = id_bit_number;
                    
                    // Speziell für die Familien-Suche: Abzweigung innerhalb der ersten 8 Bits merken
                    if (last_zero < 9) 
                    {
                        state->LastFamilyDiscrepancy = last_zero;
                    }
                }
            } 
            else 
            {
                // Keine Diskrepanz (0/1 oder 1/0) -> Die Richtung ist eindeutig vorgegeben
                search_direction = id_bit;
            }

            // Das gewählte Bit im ROM-Puffer abspeichern
            if (search_direction) 
            {
                state->ROM_NO[rom_byte_number] |= rom_byte_mask;
            } 
            else 
            {
                state->ROM_NO[rom_byte_number] &= ~rom_byte_mask;
            }

            // Das gewählte Richtungsbit an den Bus zurücksenden (schaltet nicht-passende Slaves ab)
            onewire_write_bit(search_direction);

            // Variablen für das nächste Bit vorbereiten
            id_bit_number++;
            rom_byte_mask <<= 1;

            // Wenn das Byte (8 Bits) voll ist, zum nächsten Byte wechseln
            if (rom_byte_mask == 0) {
                rom_byte_number++;
                rom_byte_mask = 1;
            }
        }

    } while (rom_byte_number < 8); // Bis alle 8 Bytes (64 Bits) durch sind

    // Suchstatus für den nächsten Durchlauf auswerten
    if (!(id_bit_number < 65)) 
    {
        // Die Suche für dieses Gerät war erfolgreich!
        state->LastDiscrepancy = last_zero;

        // Wenn keine unaufgelösten Abzweigungen mehr übrig sind, war das das letzte Gerät
        if (state->LastDiscrepancy == 0) 
        {
            state->LastDeviceFlag = true;
        }

        search_result = true;
    }

    // Falls die Suche fehlschlug oder kein Gerät gefunden wurde, Zustand zurücksetzen
    if (!search_result || !state->ROM_NO[0]) 
    {
        state->LastDiscrepancy = 0;
        state->LastDeviceFlag = false;
        search_result = false;
    }

    return search_result;
}