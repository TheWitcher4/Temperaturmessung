/**
  ******************************************************************************
  * @file    main.c
  * @author  Jendrik Dicks
  * @brief   
  ******************************************************************************
  */
/* Includes ------------------------------------------------------------------*/
#include "onewire.h"
#include "stdbool.h"
#include "stm32f4xx_hal.h"
#include "timer.h"
#include <stdint.h>
#include <stdio.h>
#include "LCD_GUI.h"
#include "lcd.h"


/**
 * @brief Erzeugt einen Reset-Impuls und prüft auf die Anwesenheit eines Sensors
 * @return 1 wenn ein Sensor antwortet , 0 wenn kein Sensor auf dem Bus ist.
 */
uint8_t onewire_reset(void) 
{
    uint8_t sensor_vorhanden = 0;

    // Bus für mindestens 480 us auf LOW ziehen 
    ONEWIRE_PD0_LOW();
    delay_us(480);

    // Bus freigeben und auf Pull-Up warten
    ONEWIRE_PD0_RELEASE();
    delay_us(70);

    // Sensor muss nun den Bus auf LOW ziehen 
    if (ONEWIRE_PD0_READ() == 0) 
    {
        sensor_vorhanden = 1; 
    }

    // Den Rest der Zeit abwarten
    delay_us(410);

    return sensor_vorhanden;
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

    // Read Slot initiieren: Bus kurz für 2 us auf LOW ziehen 
    ONEWIRE_PD0_LOW();
    delay_us(2);
    ONEWIRE_PD0_RELEASE();
    
    // Warten, bis der Sensor stabil geantwortet hat (Wert muss vor Ablauf von 15 us gelesen werden) 
    delay_us(5);

    // Wert einlesen
    if (ONEWIRE_PD0_READ()) 
    {
        bit = 1;
    }

    // Rest des 60 us Zeitschlitzes abwarten 
    delay_us(53);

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
    uint8_t id_bit_number = 1;          // Zählt das aktuell bearbeitete Bit von 1 bis 64
    uint8_t last_zero = 0;              // Merkt sich die letzte Bitposition, welche 0 war
    uint8_t rom_byte_number = 0;        // Index des aktuellen Bytes im ROM-Array (0 bis 7)
    bool id_bit, cmp_id_bit;            // Die beiden vom Bus gelesenen Bits
    bool search_direction;              // Die Richtung (0 oder 1), die der Master für den Baum wählt
    uint8_t rom_byte_mask = 1;          // Bitmaske, um das Bit im aktuellen Byte zu setzen (startet bei 1, schiebt sich nach links)
    bool search_result = false;         // Rückgabewert: true = Sensor gefunden, false = kein (weiterer) Sensor da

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

/**
 * @brief Wartet die angegebene Anzahl an Millisekunden (blockierend).
 * Gibt nichts zurück und springt erst nach Ablauf der Zeit zurück.
 */
void delay_ms(uint32_t ms) 
{
    uint32_t start = getTimeStamp(); // Startzeitpunkt in Hardware-Ticks merken
    
    // Da der Timer mit 90 MHz läuft, entsprechen 90.000 Ticks genau 1 Millisekunde
    uint32_t benoetigte_ticks = ms * 90000; 
    uint32_t time1 = getTimeStamp();
    // Blockierende Warteschleife: 
    // Solange die aktuell vergangene Zeit (jetzt - start) kleiner ist als 
    // die benötigten Ticks, bleibt das Programm in dieser Schleife gefangen.
    while ((time1 - start) < benoetigte_ticks)
    {
        time1 = getTimeStamp();
    }
}

/**
 * @brief Wartet die angegebene Anzahl an Mikrosekunden (blockierend).
 * Nutzt den 90 MHz Hardware-Timer über getTimeStamp().
 */
void delay_us(uint16_t us) 
{
    uint32_t start = getTimeStamp(); // Startzeitpunkt in Hardware-Ticks merken
    
    // Da der Timer mit 90 MHz läuft, entspricht 1 Mikrosekunde genau 90 Ticks
    // (90.000.000 Ticks/s / 1.000.000 us/s = 90 Ticks/us)
    uint32_t benoetigte_ticks = (uint32_t)us * 90; 
    
    // Blockierende Warteschleife:
    // Solange die vergangene Zeit kleiner als die benötigten Ticks ist,
    // bleibt die CPU in dieser Schleife.
    while ((getTimeStamp() - start) < benoetigte_ticks)
    {
        // Absichtlich leer: Nur warten
    }
}

int crc_lesen()
{
    char puffer[256];

    uint8_t rom_buffer[8];

    
    // Reset-Impuls senden und prüfen, ob ein Sensor antwortet
    if (onewire_reset()) 
    {
    // "Read ROM" Befehl (0x33) an den Bus senden
    onewire_write_byte(OW_READ_ROM);
    
    // Das 64-Bit Registration ROM (8 Bytes) bitweise einlesen
    for (uint8_t i = 0; i < 8; i++) 
    {
        rom_buffer[i] = onewire_read_byte();
    }
    
    // CRC-Überprüfung durchführen
    // Die ersten 7 Bytes (Family-Code + Seriennummer) werden an die CRC-Funktion übergeben.
    // Das Ergebnis muss exakt mit dem 8. Byte (Index 7) übereinstimmen.
    uint8_t calculated_crc = onewire_crc8(rom_buffer, 7);
    
    if (calculated_crc == rom_buffer[7]) 
    {
        // CRC korrekt -> ROM-ID formatiert auf dem Display ausgeben (MSB zuerst)
        //lcdGotoXY(1, 0);
        //sprintf(puffer, "Sensor gefunden! ROM-ID: ");
        //lcdPrintS(puffer);
        //for (int8_t i = 7; i >= 0; i--) 
        //{
        //     lcdPrintInt(rom_buffer[i]);
        //}
        //sprintf(puffer, "\n");
        //lcdPrintS(puffer);
    } 
    else 
    {
        // CRC fehlerhaft -> Übertragungsfehler melden
        lcdGotoXY(1, 0);
        sprintf(puffer, "Fehler: CRC-Prüfsumme ungültig! (Gelesen: 0x%02X, Berechnet: 0x%02X)\n", 
                rom_buffer[7], calculated_crc);
        lcdPrintS(puffer);
        
    }
        
    } 
    else 
    {
        // Falls kein Sensor antwortet (onewire_reset liefert 0), Fehlermeldung ausgeben
        lcdGotoXY(1, 0);
        sprintf(puffer, KEINSENSOR);
        lcdPrintS(puffer);
    }
    
    // Zyklische Wiederholung: Wartezeit vor dem nächsten Durchlauf
    delay_ms(2000);

    //Fehlerfälle noch einbauen und int zurücgeben für die Feherlauswertung
    return 0;
}
    

/**
 * @brief  Liest die aktuelle Temperatur eines einzelnen angeschlossenen DS18B20-Sensors.
 * @note   Diese Funktion blockiert für ca. 750 ms während der Messung.
 * @retval Die Temperatur in Grad Celsius.
 * Nicht mehr in Verwendung!!!
 */
double read_temperature(void) 
{
    uint8_t temp_lsb = 0;
    uint8_t temp_msb = 0;
    
    // --- MESSUNG STARTEN ---
    if (onewire_reset() == 0) 
    {
        return -999.0; // Fehler: Kein Sensor am Bus gefunden
    }
    
    onewire_write_byte(OW_SKIP_ROM);        // Direkt an den einzigen Sensor richten
    onewire_write_byte(DS18B20_CONVERT_T);   // Dem Sensoren sagen: "Messe jetzt!"
    
    // Der Sensor benötigt bei der standardmäßigen 12-Bit-Auflösung bis zu 750 ms.
    delay_ms(750);
    
    // --- MESSWERTE ABHOLEN ---
    if (onewire_reset() == 0) 
    {
        return -999.0; // Fehler: Sensor hat nach der Messung nicht geantwortet
    }
    
    onewire_write_byte(OW_SKIP_ROM);
    onewire_write_byte(DS18B20_READ_SCRATCH); // "Gib mir die Daten aus dem Speicher"
    
    // Wir lesen die ersten zwei Bytes ein (Byte 0 = LSB, Byte 1 = MSB)
    temp_lsb = onewire_read_byte();
    temp_msb = onewire_read_byte();
    
    // Der Sensor würde noch 7 weitere Bytes senden, aber uns interessieren nur 
    // diese beiden. Der nächste Reset-Impuls in der main bricht das Lesen ab.
    
    // --- MATHEMATISCHE UMRECHNUNG ---
    // Verbinde MSB und LSB zu einem vorzeichenbehafteten 16-Bit Integer (Zweierkomplement)
    int16_t raw_temp = (temp_msb << 8) | temp_lsb;
    
    // Jedes Bit entspricht beim DS18B20 genau 0.0625 °C. 
    // Durch Multiplikation wird das Vorzeichen automatisch korrekt als double berechnet.
    double temperature = (double)raw_temp * 0.0625;
    
    return temperature;
}

int search_sensor(uint8_t *sensor_count, uint8_t sensor_ids[][8])
{
    // =========================================================================
    // SENSOR-SUCHE (NAMEN ERMITTELN & SPEICHERN)
    // =========================================================================
    lcdPrintlnS("Suche Sensoren...");

    // Ein leeres Such-Objekt erstellen. Wenn alles 0 ist, startet die Suche ganz vorne.
    OW_SearchState search_state = {0};

    // onewire_Search liefert true, solange ein weiteres Gerät gefunden wurde
    while (onewire_Search(&search_state) && (*sensor_count < MAX_SENSORS)) 
    {
        // Zur Sicherheit die CRC-Prüfsumme der gefundenen ID kontrollieren
        if (onewire_crc8(search_state.ROM_NO, 7) == search_state.ROM_NO[7]) 
        {
            // ID im Array abspeichern
            for (int i = 0; i < 8; i++) 
            {
                sensor_ids[*sensor_count][i] = search_state.ROM_NO[i];
            }
            (*sensor_count)++;
        }
        
        // Wenn das LastDeviceFlag von der Funktion gesetzt wurde, gibt es keine Slaves mehr
        if (search_state.LastDeviceFlag) 
        {
            break;
        }
    }
    return 0;
}

int get_temp(uint8_t *sensor_count, uint8_t sensor_ids[][8])
{
    // =========================================================================
    // ZYKLISCHE ABFRAGE DER TEMPERATUREN
    // =========================================================================

    char lcd_buffer[32];
    double durchschnitt;

    // Cursor auf Position Spalte 0, Zeile 0 zurücksetzen
    lcdGotoXY(0, 0); 
    lcdPrintlnS("=== 1-Wire-Anzeige ===");

    for(int i = 0; i < 1; i++)
    {
        lcdGotoXY(1, 1); 
        if (sensor_count == 0) 
        {
            lcdPrintlnS("Keine Sensoren gefunden!");
        } 
        else 
        {
            // Alle gespeicherten Sensoren nacheinander durchgehen
            for (uint8_t s = 0; s < *sensor_count; s++) 
            {
                // ---- MESSUNG FÜR DIESEN SENSOR STARTEN ----
                if (onewire_reset()) 
                {
                    onewire_write_byte(OW_MATCH_ROM); // Sensor gezielt ansprechen
                    for (int i = 0; i < 8; i++) 
                    {
                        onewire_write_byte(sensor_ids[s][i]); // Die 8-Byte ID senden
                    }
                    onewire_write_byte(DS18B20_CONVERT_T); // Messung starten
                    
                    // Da die Sensoren parasitär über den 3.3k Widerstand versorgt werden,
                    // warten jeweils die 750 ms ab.
                    delay_ms(750); 
                    
                    // ---- MESSWERTE ABHOLEN ----
                    if (onewire_reset()) 
                    {
                        onewire_write_byte(OW_MATCH_ROM);
                        for (int i = 0; i < 8; i++) 
                        {
                            onewire_write_byte(sensor_ids[s][i]);
                        }
                        onewire_write_byte(DS18B20_READ_SCRATCH); // Scratchpad auslesen
                        
                        uint8_t temp_lsb = onewire_read_byte();
                        uint8_t temp_msb = onewire_read_byte();
                        
                        // ---- RECHNEN & ANZEIGEN ----
                        int16_t raw_temp = (temp_msb << 8) | temp_lsb;
                        double temperature = (double)raw_temp * 0.0625;
                        
                        // Durschnitt berechnen
                        durchschnitt += temperature;
                        
                        /*
                        if(raw_temp == -1)
                        {
                            sprintf(lcd_buffer, "Sensor %d: Stoerung der Sensordaten!", s + 1);
                            lcdPrintlnS(lcd_buffer);
                        }
                        else 
                        {
                            // Text für das LCD formatieren 
                            sprintf(lcd_buffer, "Sensor %d: %.2f Grad", s + 1, temperature);
                            lcdPrintlnS(lcd_buffer); // Drucken und automatisch in die nächste Zeile springen
                        }
                        */
                        
                        // Text für das LCD formatieren 
                        sprintf(lcd_buffer, "Sensor %d: %.2f Grad", s + 1, temperature);
                        lcdPrintlnS(lcd_buffer); // Drucken und automatisch in die nächste Zeile springen
                    } 
                    else 
                    {
                        sprintf(lcd_buffer, "Sensor %d: Read Error", s + 1);
                        lcdPrintlnS(lcd_buffer);
                    }
                } 
                else 
                {
                    sprintf(lcd_buffer, "Sensor %d: Offline", s + 1);
                    lcdPrintlnS(lcd_buffer);
                }
            }
        }
        
        // Wartezeit am Ende der gesamten Runde bis zum nächsten Durchlauf
        delay_ms(1000);
    }
    sprintf(lcd_buffer, "Durchschnitt: %.2f", (durchschnitt / *sensor_count));
    lcdPrintlnS(lcd_buffer);
    delay_ms(2000);
    GUI_clear(WHITE);
}