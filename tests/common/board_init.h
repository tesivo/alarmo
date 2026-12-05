/**
 * Init hardware condivisa fra i test custom dell'Alarmo.
 *
 * Ripresa 1:1 dall'init di usb_payload/source/main.c (GaryOderNichts, 2024),
 * resa riutilizzabile (non-static, un'unica funzione d'ingresso) cosi' ogni
 * test in tests/<nome>/ puo' richiamarla senza duplicare il codice e senza
 * toccare usb_payload/.
 *
 * Configura: DMA, bus FMC (per l'LCD), MDMA (trasferimenti LCD), TIM3
 * (PWM retroilluminazione), ADC1/ADC2 (lettura dial). Non tocca i clock di
 * sistema: gira con quanto gia' impostato dal 2ndloader Nintendo, esattamente
 * come fa il payload originale.
 */
#pragma once

#include <stm32h7xx_hal.h>

extern SRAM_HandleTypeDef fmcHandle;
extern TIM_HandleTypeDef tim3Handle;
extern MDMA_HandleTypeDef mdmaHandle;
extern ADC_HandleTypeDef adcHandle;
extern DMA_HandleTypeDef dmaHandle;
extern ADC_HandleTypeDef adc2Handle;
extern DMA_HandleTypeDef dma2Handle;

/**
 * Inizializza DMA, FMC, MDMA, TIM3 (backlight) e ADC1/ADC2 (dial), in questo
 * ordine. Da chiamare dopo HAL_Init() e prima di INPUT_Init()/LCD_Init().
 */
void BOARD_Init(void);

/** Conversione HSV -> RGB (h,s,v in [0,1]), utile per colori "a ruota". */
void BOARD_HSV2RGB(float h, float s, float v, float *r, float *g, float *b);
