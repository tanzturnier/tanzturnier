// Menü „Hilfe“: Anleitung, Diagnose, Assistent, Lizenzen, Updates und „Über Tanzturnier“.
#pragma once

namespace tz {

class AssistentAnbindung;
class DiagnoseAnbindung;
class Hauptfenster;
class UpdateAnbindung;
class Verbandsaktionen;

struct Hilfeteile { // entstehen mit dem Menü, weil sie ihre Punkte selbst einsetzen
    DiagnoseAnbindung *diagnose = nullptr;
    AssistentAnbindung *assistent = nullptr;
    UpdateAnbindung *update = nullptr;
};
Hilfeteile baueHilfemenue(Hauptfenster *fenster, Verbandsaktionen *verband);

} // namespace tz
