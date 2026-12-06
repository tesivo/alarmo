# Release del test "dice"

Una cartella per versione, ognuna con dentro `a.bin` già pronto —
nessuna rinomina da fare, basta copiare il file dentro alla cartella
della versione che vuoi provare sul drive USB dell'Alarmo insieme a
`MarkFile`.

- **v1** — primo tentativo, rotto: passava le coordinate dell'angolo
  opposto a `LCD_DrawRect(x, y, w, h, ...)` invece di larghezza/altezza,
  disegnava un pattern a griglia invece del dado.
- **v2** — prima versione funzionante. Corregge il bug di `LCD_DrawRect`
  sopra: i parametri 3/4 sono larghezza/altezza, non le coordinate
  dell'angolo opposto.
- **v3** — dado D&D multi-tipo e multi-dado:
  - ruota la manopola per scegliere il tipo (d4/d6/d8/d10/d12/d20,
    un colore diverso per tipo — niente font di testo disponibile);
  - premi la manopola per lanciare, come in v2;
  - tasto indietro/notifica per togliere/aggiungere dadi a schermo (1-4);
  - risultati del d6 a pallini (come v2); sugli altri tipi (fino a 20)
    un display a 7 segmenti disegnato a rettangoli;
  - ombra + bordo chiaro/scuro (bevel) su ogni dado per un rilievo
    "pseudo-3D" leggero, sempre solo con `LCD_DrawRect`.
