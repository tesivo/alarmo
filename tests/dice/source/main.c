/**
 * Test "dice" v3: dado D&D multi-tipo e multi-dado.
 *
 * - Ruotando la manopola (dial) si sceglie il TIPO di dado (d4/d6/d8/d10/d12/d20):
 *   un colore diverso per tipo, come nei set di dadi D&D veri (nessun font di
 *   testo disponibile per scrivere "d20" ecc., quindi il tipo si riconosce dal
 *   colore).
 * - Premendo la manopola si lancia (animazione + risultato), come in v2.
 * - Tasto indietro / notifica: tolgono/aggiungono un dado a schermo (1..4).
 * - I risultati 1-6 sul d6 restano a pallini (come v2). Sugli altri tipi
 *   (valori fino a 20) il numero e' mostrato con un display a 7 segmenti
 *   disegnato a rettangoli (nessun font disponibile: cifre "da calcolatrice").
 * - Rilievo "pseudo-3D leggero": ombra + bordo chiaro/scuro (bevel) attorno
 *   ad ogni dado. Niente motore grafico a pixel: solo altri LCD_DrawRect.
 *
 * Riusa (via board_init.h) l'init hardware di Gary (DMA/FMC/MDMA/TIM3/ADC)
 * e le librerie LCD/INPUT originali, senza toccare usb_payload/.
 */
#include "main.h"
#include "board_init.h"
#include "libalarmo/lcd.h"
#include "libalarmo/input.h"

// --- Tipi di dado -------------------------------------------------------

enum {
    DIE_D4 = 0,
    DIE_D6,
    DIE_D8,
    DIE_D10,
    DIE_D12,
    DIE_D20,
    DIE_TYPE_COUNT
};

static const int DIE_SIDES[DIE_TYPE_COUNT] = { 4, 6, 8, 10, 12, 20 };

// Un colore diverso per tipo, come i set di dadi D&D colorati.
static const uint8_t DIE_COLOR[DIE_TYPE_COUNT][3] = {
    { 120, 200, 120 }, // d4  verde
    { 235, 235, 235 }, // d6  bianco (classico, come v2)
    { 190, 140, 230 }, // d8  viola
    { 235, 160,  60 }, // d10 arancio
    { 220,  70,  70 }, // d12 rosso
    { 230, 195,  60 }, // d20 oro
};

#define BG_R 20
#define BG_G 20
#define BG_B 40
#define PIP_R 25
#define PIP_G 25
#define PIP_B 25
#define MAX_DICE 4

// Maschere a 9 bit (griglia 3x3) per le facce del d6. Invariato da v2.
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

// --- Display a 7 segmenti ------------------------------------------------
// Per i tipi di dado diversi dal d6 i risultati vanno da 1 a 20: niente
// pallini, serve un numero. Non c'e' nessun font di testo nel codice, quindi
// disegniamo le cifre "da calcolatrice" con segmenti = rettangoli pieni.
// bit segmento: a=0(sopra) b=1(alto-dx) c=2(basso-dx) d=3(sotto)
//               e=4(basso-sx) f=5(alto-sx) g=6(centrale)
static const uint8_t SEG7[10] = {
    0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F,
};

static void draw_digit(int x, int y, int w, int h, int digit, uint8_t r, uint8_t g, uint8_t b)
{
    if (digit < 0 || digit > 9) {
        return;
    }

    int t = w / 4;
    if (t < 3) {
        t = 3;
    }
    int halfH = h / 2;
    uint8_t mask = SEG7[digit];

    if (mask & 0x01) LCD_DrawRect(x + t / 2, y, w - t, t, r, g, b);                        // a
    if (mask & 0x02) LCD_DrawRect(x + w - t, y, t, halfH, r, g, b);                        // b
    if (mask & 0x04) LCD_DrawRect(x + w - t, y + halfH, t, halfH, r, g, b);                // c
    if (mask & 0x08) LCD_DrawRect(x + t / 2, y + h - t, w - t, t, r, g, b);                // d
    if (mask & 0x10) LCD_DrawRect(x, y + halfH, t, halfH, r, g, b);                        // e
    if (mask & 0x20) LCD_DrawRect(x, y, t, halfH, r, g, b);                                // f
    if (mask & 0x40) LCD_DrawRect(x + t / 2, y + halfH - t / 2, w - t, t, r, g, b);        // g
}

// Disegna un numero 1-20 centrato nel rettangolo (x0,y0,w,h): una o due cifre.
static void draw_number(int x0, int y0, int w, int h, int value, uint8_t r, uint8_t g, uint8_t b)
{
    if (value <= 0) {
        return; // stato di attesa: nessun numero
    }

    char digits[2];
    int n = 0;
    if (value >= 10) {
        digits[n++] = (char)(value / 10);
    }
    digits[n++] = (char)(value % 10);

    int digitW = w * 2 / 5;
    int digitH = h * 3 / 5;
    int gap = w / 10;
    int totalW = digitW * n + gap * (n - 1);
    int startX = x0 + (w - totalW) / 2;
    int startY = y0 + (h - digitH) / 2;

    for (int i = 0; i < n; i++) {
        draw_digit(startX + i * (digitW + gap), startY, digitW, digitH, digits[i], r, g, b);
    }
}

// --- Layout: celle per 1..4 dadi su schermo 320x240 ---------------------

typedef struct { int x, y, w, h; } Cell;

static int layout_cells(int count, Cell cells[MAX_DICE])
{
    if (count < 1) {
        count = 1;
    }
    if (count > MAX_DICE) {
        count = MAX_DICE;
    }

    switch (count) {
    case 1:
        cells[0] = (Cell){ 60, 20, 200, 200 };
        break;
    case 2:
        cells[0] = (Cell){  20, 40, 130, 160 };
        cells[1] = (Cell){ 170, 40, 130, 160 };
        break;
    case 3:
        cells[0] = (Cell){  10, 40, 96, 160 };
        cells[1] = (Cell){ 112, 40, 96, 160 };
        cells[2] = (Cell){ 214, 40, 96, 160 };
        break;
    case 4:
    default:
        cells[0] = (Cell){  15,  15, 140, 100 };
        cells[1] = (Cell){ 165,  15, 140, 100 };
        cells[2] = (Cell){  15, 125, 140, 100 };
        cells[3] = (Cell){ 165, 125, 140, 100 };
        break;
    }
    return count;
}

// --- Pseudo-3D leggero: ombra + bordo chiaro/scuro (bevel) --------------

static void draw_die_cell(Cell c, int dieType, int face)
{
    uint8_t dr = DIE_COLOR[dieType][0];
    uint8_t dg = DIE_COLOR[dieType][1];
    uint8_t db = DIE_COLOR[dieType][2];

    // Ombra, spostata in basso a destra.
    const int shadowOff = 6;
    LCD_DrawRect(c.x + shadowOff, c.y + shadowOff, c.w, c.h, BG_R / 2, BG_G / 2, BG_B / 2);

    // Faccia del dado.
    LCD_DrawRect(c.x, c.y, c.w, c.h, dr, dg, db);

    // Bevel: bordo chiaro sopra/sinistra, bordo scuro sotto/destra (rilievo).
    const int bevel = 5;
    uint8_t hr = (uint8_t)(dr + (255 - dr) / 2);
    uint8_t hg = (uint8_t)(dg + (255 - dg) / 2);
    uint8_t hb = (uint8_t)(db + (255 - db) / 2);
    uint8_t sr = (uint8_t)(dr * 2 / 3);
    uint8_t sg = (uint8_t)(dg * 2 / 3);
    uint8_t sb = (uint8_t)(db * 2 / 3);

    LCD_DrawRect(c.x, c.y, c.w, bevel, hr, hg, hb);               // sopra: chiaro
    LCD_DrawRect(c.x, c.y, bevel, c.h, hr, hg, hb);               // sinistra: chiaro
    LCD_DrawRect(c.x, c.y + c.h - bevel, c.w, bevel, sr, sg, sb); // sotto: scuro
    LCD_DrawRect(c.x + c.w - bevel, c.y, bevel, c.h, sr, sg, sb); // destra: scuro

    if (face <= 0) {
        return; // stato di attesa: solo la faccia vuota
    }

    if (dieType == DIE_D6) {
        // Pallini classici (come v2), scalati alla dimensione della cella.
        int cellW = c.w / 3;
        int cellH = c.h / 3;
        int pipSize = cellW / 2;
        if (pipSize < 8) {
            pipSize = 8;
        }
        const uint16_t mask = FACE_PIPS[face];
        for (int row = 0; row < 3; row++) {
            for (int col = 0; col < 3; col++) {
                int bit = row * 3 + col;
                if (!(mask & (1u << bit))) {
                    continue;
                }
                int cx = c.x + cellW * col + cellW / 2;
                int cy = c.y + cellH * row + cellH / 2;
                LCD_DrawRect(cx - pipSize / 2, cy - pipSize / 2, pipSize, pipSize, PIP_R, PIP_G, PIP_B);
            }
        }
    } else {
        // Numero (1 o 2 cifre) col display a 7 segmenti.
        draw_number(c.x, c.y, c.w, c.h, face, PIP_R, PIP_G, PIP_B);
    }
}

static void draw_all(int dieType, int diceCount, const int faces[MAX_DICE])
{
    LCD_DrawRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, BG_R, BG_G, BG_B);

    Cell cells[MAX_DICE];
    int n = layout_cells(diceCount, cells);
    for (int i = 0; i < n; i++) {
        draw_die_cell(cells[i], dieType, faces[i]);
    }
}

// --- PRNG xorshift32 (invariato da v2) -----------------------------------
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

// --- Selezione del tipo di dado dalla rotazione della manopola -----------
// INPUT_GetDial() restituisce un angolo continuo 0-360 gradi. Dividiamo il
// giro in 6 settori uguali, uno per tipo di dado. Per evitare "sfarfallio"
// quando l'angolo oscilla appena sul bordo fra due settori (rumore ADC),
// cambiamo tipo solo quando lo stesso nuovo settore viene letto per due
// giri di loop consecutivi (~20ms), non al primo campione.
static int dial_to_sector(float degrees)
{
    int sector = (int)(degrees / 60.0f);
    if (sector < 0) {
        sector = 0;
    }
    if (sector >= DIE_TYPE_COUNT) {
        sector = DIE_TYPE_COUNT - 1;
    }
    return sector;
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

    int dieType = DIE_D6;
    int diceCount = 1;
    int faces[MAX_DICE] = { 0, 0, 0, 0 };

    int pendingSector = dial_to_sector(INPUT_GetDial());

    // Stato di attesa iniziale: dado bianco vuoto, pronto al primo lancio.
    draw_all(dieType, diceCount, faces);
    LCD_DISPON();

    rng_state = (HAL_GetTick() << 1) ^ 0xDEADBEEFu;

    uint32_t prevButtons = INPUT_GetButtons();

    while (1) {
        // Fa avanzare il generatore ad ogni giro, cosi' il valore al
        // momento del lancio dipende dal timing non deterministico
        // dell'utente, non da uno stato prevedibile.
        rng_next();

        // --- Rotazione manopola -> tipo di dado ---
        int sector = dial_to_sector(INPUT_GetDial());
        if (sector == pendingSector && sector != dieType) {
            dieType = sector;
            for (int i = 0; i < MAX_DICE; i++) {
                faces[i] = 0;
            }
            draw_all(dieType, diceCount, faces);
        }
        pendingSector = sector;

        uint32_t buttons = INPUT_GetButtons();

        // --- Tasto indietro: -1 dado a schermo (minimo 1) ---
        if ((buttons & BUTTON_BACK) && !(prevButtons & BUTTON_BACK)) {
            if (diceCount > 1) {
                diceCount--;
                draw_all(dieType, diceCount, faces);
            }
        }

        // --- Tasto notifica: +1 dado a schermo (massimo 4) ---
        if ((buttons & BUTTON_NOTIFICATION) && !(prevButtons & BUTTON_NOTIFICATION)) {
            if (diceCount < MAX_DICE) {
                diceCount++;
                draw_all(dieType, diceCount, faces);
            }
        }

        // --- Pressione manopola: lancio di tutti i dadi a schermo ---
        if ((buttons & BUTTON_DIAL) && !(prevButtons & BUTTON_DIAL)) {
            int sides = DIE_SIDES[dieType];

            // Breve animazione: facce casuali per ~360ms prima del risultato.
            for (int i = 0; i < 12; i++) {
                for (int d = 0; d < diceCount; d++) {
                    faces[d] = (int)(rng_next() % sides) + 1;
                }
                draw_all(dieType, diceCount, faces);
                HAL_Delay(30);
            }

            for (int d = 0; d < diceCount; d++) {
                faces[d] = (int)(rng_next() % sides) + 1;
            }
            draw_all(dieType, diceCount, faces);
        }

        prevButtons = buttons;

        HAL_Delay(10);
    }
}
