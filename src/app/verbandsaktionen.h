// Was das Hauptfenster mit den Verbänden austauscht: Menüeinträge und Dialoge zu ESV, WDSF und TAF.
#pragma once

#include "fensterzugang.h"

#include <QObject>

#include <string>

class QMenu;
class QPushButton;
class QStatusBar;

namespace tz {

class Verbandsaktionen final : public QObject {
public:
    explicit Verbandsaktionen(const Fensterzugang &fenster);

    void baueMenue(QMenu *turnier);
    void baueStatusknoepfe(QStatusBar *zeile);
    void zeigeWdsfKnopf();
    void zeigeLizenzhinweis(); // Statuszeile: ESV-Turniere, aber keine Programmlizenz zum Senden
    void zeigeLizenz(); // Hilfe → Programmlizenz …

    void pruefeEsvMeldestand();
    void oeffneEsvDatei(int turnier, bool ausfall);

private:
    bool gesperrt() const;
    int gewaehltes(const QString &hinweis) const;
    bool haelt() const;
    QString wdsfToken() const;
    bool vorErsetzenGesichert() const;
    bool tafTurnierGewaehlt(int index); // sagt es auch: kein Austausch mit der WDSF

    void esvStartlisteAktualisieren(); // Startliste der ESV noch einmal laden
    void esvAusfaelleMelden(); // alle noch nicht gemeldeten Ausfälle
    void erinnereAnAusfaelle(const std::string &tag);
    void esvRangliste();
    void wdsfUebernehmen(bool nurOffizielle = false);
    void wdsfAktualisieren(); // alle WDSF-Turniere der Veranstaltung
    void wdsfLizenzen(); // Bestand herunterladen, Lizenzen prüfen, im Bestand suchen
    void wdsfRangliste(); // Weltrangliste und Sternpaare zum gewählten Turnier
    void wdsfOffizielleHochladen(); // Wertungsgericht, Chairperson, Protokoll und Musik des gewählten Turniers zur WDSF
    void wdsfHochladen(); // Ergebnisse des gewählten Turniers zur WDSF, mit Vorschau, Bestätigung und Programmlizenz

    Fensterzugang m_f;
    QPushButton *m_wdsfKnopf = nullptr;
    QPushButton *m_lizenzKnopf = nullptr;
};

} // namespace tz
