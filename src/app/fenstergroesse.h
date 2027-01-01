// Dialoge wachsen mit ihrem Inhalt. Qt vergrößert ein offenes Fenster nicht von selbst, wenn
// Zeilen dazukommen und darin eine Beschriftung umbricht: Felder liegen dann übereinander, Text ist
// abgeschnitten, bis der Nutzer am Fenster zieht.
//
// Beim Öffnen passen Fenster auf den Bildschirm: 1920 x 1080 bei 150 % sind nur 1280 x 720 Punkte.
#pragma once

class QWidget;

namespace tz {

// Einmal nach dem Anlegen der QApplication; wirkt auf alle Dialoge und Hauptfenster. Ein Dialog wird dabei nur
// höher, nie niedriger, und nie höher als der Bildschirm.
void richteFenstergroesseEin();

// Fenster, das weder Dialog noch Hauptfenster ist: vor show() auf den Bildschirm begrenzen.
// Nicht für die Videoausgabe, dort ist die Größe das Bildformat.
void begrenzeAufBildschirm(QWidget *fenster);

// Startfenster auf macOS: vor show(), aber mit fertigem Inhalt. Das System setzt es sonst etwas
// über die Mitte.
void zentriere(QWidget *fenster);

} // namespace tz
