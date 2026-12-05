/**
 * Test "dice": lancio di un dado 1-6 premendo il tasto del dial.
 * Mostrato solo a colori/forme (nessun font di testo disponibile nel
 * codice attuale): un dado classico disegnato con rettangoli pieni
 * (faccia bianca + pallini neri), stile dado da gioco reale.
 *
 * Riusa (via board_init.h) l'init hardware di Gary (DMA/FMC/MDMA/TIM3/ADC)
 * e le librerie LCD/INPUT originali, senza toccare usb_payload/.
 */
#include "main.h"
#include "board_init.h"
#include "libalarmo/lcd.h"
#include "libalarmo/input.h"

// --- Layout del dado -------------------------------------------------------

// Quadrato del dado, centrato sullo schermo 320x240.
// ATTENZIONE: LCD_DrawRect(x, y, w, h, ...) vuole origine + LARGHEZZA/ALTEZZA,
// non le coordinate dell'angolo opposto (coincidenza nell'unico uso che ne
// fa Gary, sempre con origine (0,0): li' le due interpretazioni combaciano).
#define DIE_X0 60
#define DIE_Y0 20
#define DIE_W 200
#define DIE_H 200
#define PIP_SIZE 36

// Colori
#define BG_R 20
#define BG_G 20
#define BG_B 40
#define DIE_R 235
#define DIE_G 235
#define DIE_B 235
#define PIP_R 25
#define PIP_G 25
#define PIP_B 25

// Maschere a 9 bit (griglia 3x3: TL,TM,TR,ML,C,MR,BL,BM,BR) per ogni faccia.
// bit0=TL bit1=TM bit2=TR bit3=ML bit4=C bit5=MR bit6=BL bit7=BM bit8=BR
static const uint16_t FACE_PIPS[7] = {
    0,      // 0 = stato di attesa, nessun pallino
    0x010,  // 1: C
    0x101,  // 2: TL, BR
    0x111,  // 3: TL, C, BR
    0x145,  // 4: TL, TR, BL, BR
    0x155,  // 5: TL, TR, C, BL, BR
    0x16D,  // 6: TL, TR, ML, MR, BL, BR
};

// --- PRNG xorshift32 ---------------------------------------------------
// Nessuna periferica RNG hardware e' inizializzata: usiamo un generatore
// software, fatto avanzare ad ogni giro del loop principale (non solo al
// lancio). Cosi' il risultato dipende dal "jitter" del tempo di reazione
// umano fra un giro e l'altro, non da un seed fisso prevedibile.
static uint32_t rng_state;

static uint32_t rng_next(void)
{
    uint32_t x = rng_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rng_state = x;
    return x;
}

static void draw_die(int face)
{
    // Sfondo
    LCD_DrawRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, BG_R, BG_G, BG_B);

    // Faccia del dado
    LCD_DrawRect(DIE_X0, DIE_Y0, DIE_W, DIE_H, DIE_R, DIE_G, DIE_B);

    if (face < 1 || face > 6) {
        return;
    }

    const int cellW = DIE_W / 3;
    const int cellH = DIE_H / 3;
    const uint16_t mask = FACE_PIPS[face];

    for (int row = 0; row < 3; row++) {
        for (int col = 0; col < 3; col++) {
            int bit = row * 3 + col;
            if (!(mask & (1u << bit))) {
                continue;
            }

            int cx = DIE_X0 + cellW * col + cellW / 2;
            int cy = DIE_Y0 + cellH * row + cellH / 2;

            LCD_DrawRect(cx - PIP_SIZE / 2, cy - PIP_SIZE / 2,
                         PIP_SIZE, PIP_SIZE,
                         PIP_R, PIP_G, PIP_B);
        }
    }
}

int main(void)
{
    SCB_EnableICache();
    SCB_EnableDCache();
    __enable_irq();

    HAL_Init();

    // TODO come in usb_payload: giriamo con il clock gia' impostato dal
    // 2ndloader Nintendo (nessuna SystemClock_Config()).

    BOARD_Init();
    INPUT_Init();
    LCD_Init();
    LCD_SetBrightness(1.0f);

    // Stato di attesa iniziale: dado bianco vuoto, pronto al primo lancio.
    draw_die(0);
    LCD_DISPON();

    rng_state = (HAL_GetTick() << 1) ^ 0xDEADBEEFu;

    uint32_t prevButtons = INPUT_GetButtons();

    while (1) {
        // Fa avanzare il generatore ad ogni giro, cosi' il valore al
        // momento della pressione dipende dal timing non deterministico
        // dell'utente, non da uno stato prevedibile.
        rng_next();

        uint32_t buttons = INPUT_GetButtons();

        // Fronte di salita sul tasto del dial: lancio singolo per pressione.
        if ((buttons & BUTTON_DIAL) && !(prevButtons & BUTTON_DIAL)) {
            // Breve animazione: facce casuali per ~360ms prima del risultato.
            for (int i = 0; i < 12; i++) {
                int animFace = (rng_next() % 6) + 1;
                draw_die(animFace);
                HAL_Delay(30);
            }

            int result = (rng_next() % 6) + 1;
            draw_die(result);
        }

        prevButtons = buttons;

        HAL_Delay(10);
    }
}
