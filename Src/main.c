/**
  ******************************************************************************
  * @file    main.c
  * @author  Franz Korf
  * @brief   Kleines Testprogramm fuer neu erstelle Fonts.
  ******************************************************************************
  */
/* Includes ------------------------------------------------------------------*/

#include "stm32f4xx_hal.h"
#include "init.h"
#include "LCD_GUI.h"
#include "LCD_Touch.h"
#include "lcd.h"
#include "fontsFLASH.h"
#include "additionalFonts.h"
#include "error.h"
#include <stdio.h>
#include "onewire.h"
#include "timer.h"






// HINWEIS: Ersetze diese Makros mit den tatsächlichen Registern deines ITS-Boards
// (z.B. über die GPIO-Bibliothek des STM32 / HAL_GPIO_WritePin oder direkt per Bit-Shifting)
#define ONEWIRE_PD1_HIGH()      /* TODO: PD1 permanent auf logisch 1 (3,3V) setzen */



int main(void) 
{
    //Hardware-initialisierung
    initITSboard();
    GUI_init(DEFAULT_BRIGHTNESS);
    initTimer();
    //LCD-Schriftgröße
    lcdSetFont(16);
    
    // Hardware initialisieren
    // PD1 muss permanent auf 1 (3,3V) getrieben werden, um die parasitäre 
    // Stromversorgung über den 3.3 kOhm Widerstand sicherzustellen.
    ONEWIRE_PD1_HIGH();
    
    // Kurze Pause, damit sich die Spannung auf dem Bus stabilisieren kann
    delay_ms(100);
    
    // Speicherplatz für die ROM-IDs der gefundenen Sensoren (3 Sensoren à 8 Bytes)
    uint8_t sensor_ids[MAX_SENSORS][8];
    char lcd_buffer[32];

    while(1)
    {
        uint8_t sensor_count = 0;
        lcdGotoXY(0, 0); 
        //Sensoren suchen und in sensoren_ids speichern & sensore_count um die Anzahl der gefundenen Sensoren erhöhen
        search_sensor(&sensor_count, sensor_ids);

        // Kurze Rückmeldung über die Anzahl gefundener Sensoren auf dem Display ausgeben
        sprintf(lcd_buffer, "%d Sensoren bereit.", sensor_count);
        lcdPrintlnS(lcd_buffer);
        delay_ms(2000); // 1,5 Sekunden stehen lassen
        GUI_clear(WHITE);
        
        get_temp(&sensor_count, sensor_ids);
    }
    
    return 0; // Wird nie erreicht
}
