# Release del test "dice"

Una cartella per versione, ognuna con dentro `a.bin` già pronto —
nessuna rinomina da fare, basta copiare il file dentro alla cartella
della versione che vuoi provare sul drive USB dell'Alarmo insieme a
`MarkFile`.

- **v2** — prima versione funzionante. Corregge `LCD_DrawRect(x, y, w, h, ...)`:
  prende origine + larghezza/altezza, non le coordinate dell'angolo
  opposto. La v1 (non presente qui, passava le coordinate finali)
  disegnava un pattern a griglia invece del dado.
