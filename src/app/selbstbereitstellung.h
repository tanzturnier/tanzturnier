// Veranstaltung von selbst im Netz bereitstellen (Nutzervorgabe 2026-12-20): prüft im Takt, ob die offene, gespeicherte
// Veranstaltung bereitgestellt werden soll, merkt sich, wann nicht, und nennt den Grund für die Statusleiste.
// Ohne Fenster; was sie vom Programm braucht, kommt über die Umgebung herein (NetzAnbindung, netzdialoge.h).
#pragma once

#include "netzbetrieb.h"

#include <QCoreApplication>
#include <QObject>

#include <functional>

namespace tz {

class SelbstBereitstellung final : public QObject {
    Q_DECLARE_TR_FUNCTIONS(tz::NetzAnbindung)
public:
    // Alle müssen gesetzt sein.
    struct Umgebung {
        std::function<const Veranstaltung &()> veranstaltung;
        std::function<QString()> pfad;
        std::function<bool()> zeigtAuswahl;
        std::function<bool()> nurAnsicht;
        std::function<bool()> sucht;              // Suchdialog offen
        std::function<bool()> speichere;
        std::function<Netzbetrieb *()> vorhanden; // kann leer sein
        std::function<Netzbetrieb *()> betrieb;   // legt ihn bei Bedarf an
        std::function<bool(const QString &titel, const QString &text)> frage;
        std::function<void(const QString &titel, const QString &text)> melde; // nicht modal
        std::function<void(const Netzziel &)> verbinde;
        std::function<void()> anzeigen;           // der Ruhetext hat sich geändert
    };
    SelbstBereitstellung(Umgebung u, QObject *eltern);

    bool an() const { return m_an; }
    void setzeVorgabe(bool an) { m_an = an; } // beim Programmstart, prüft noch nichts
    void setzeAn(bool an);
    void pruefe();
    // Von Hand beendet: diese Veranstaltung nicht gleich wieder von selbst. Leer = wieder erlauben.
    void setzeNichtVonSelbst(const QString &kennung) { m_nichtVonSelbst = kennung; }
    // Statusleiste ohne Teilnahme (z. B. „erst speichern“)
    QString ruhetext() const { return m_ruheText; }

private:
    void setzeRuhetext(const QString &text);
    QString gesicherteKennung();
    QString ruhetextNichtVonSelbst(const QString &kennung) const;
    void stelleVonSelbstBereit(const QString &kennung);
    void frageStattdessenVerbinden(const Netzziel &z);

    Umgebung m_u;
    bool m_an = true;
    bool m_fragtGerade = false;
    QString m_nichtVonSelbst;   // Kennung: von Hand beendet oder läuft schon woanders
    QString m_ruheText;
    QString m_kennungGesichert; // alte Datei ohne Kennung: einmal gespeichert (kein Wiederholen bei Fehler)
};

} // namespace tz
