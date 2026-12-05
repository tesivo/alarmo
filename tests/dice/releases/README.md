# Release del test "dice"

Copie di `a.bin` versionate, per tenere traccia di cosa si è provato
sull'Alarmo reale. **Il file va sempre rinominato in `a.bin` prima di
copiarlo sul dispositivo** (il 2ndloader Nintendo esegue solo un file
con quel nome esatto, non è configurabile).

- **v2** — prima versione funzionante. Corregge `LCD_DrawRect(x, y, w, h, ...)`:
  prende origine + larghezza/altezza, non le coordinate dell'angolo
  opposto. La v1 (non presente qui, passava le coordinate finali)
  disegnava un pattern a griglia invece del dado.
