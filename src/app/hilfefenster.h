// Menü „Hilfe“: Kurzanleitung, Tastenkürzel und „Über Tanzturnier“.
#pragma once

#include <QString>

class QMenuBar;
class QWidget;

namespace tz {

void zeigeKurzanleitung(QWidget *eltern);
void zeigeTastenkuerzel(QWidget *eltern, const QMenuBar *menueleiste);
// Liste der Tastenkürzel: aus den Menüs gelesen, dazu die der Erfassung.
QString tastenkuerzelText(const QMenuBar *menueleiste);
void zeigeUeber(QWidget *eltern);

} // namespace tz
