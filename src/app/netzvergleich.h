// Was fehlt am Hauptrechner? Vergleicht, was dieser Rechner empfangen hat oder bestätigt bekam, mit dem Stand einer neuen
// Bereitstellung. Rechnet nur: Prüfliste, Merklisten und Meldungen schreibt der Netzbetrieb. Getestet in tst_netzteile.
#pragma once

#include "kern/modell.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QMap>
#include <QSet>
#include <QString>
#include <QStringList>

#include <functional>

namespace tz {

// Prüfsumme eines Turnierteils ohne das, was der Check-in einträgt.
QString vergleichssumme(const QJsonObject &teil);

// Die empfangenen Turniere und Zahlungen mit ihren früheren Ständen. Bleibt beim Trennen im Speicher: Zu einem Ersatzrechner
// verbindet man sich von Hand neu.
class Empfangsverlauf {
public:
    struct Empfangen {
        QJsonObject teil;
        QStringList verlauf; // Prüfsummen der früheren, ohne `teil`
    };
    struct Aelter {
        int turnier = 0;
        QJsonObject teil; // zuletzt empfangen
        QJsonArray starter;
        QStringList frueher; // Prüfsummen, die letzte ist die von `teil`
    };
    struct Stand { // wie empfangen
        QJsonObject kopf;
        QMap<int, QJsonObject> teile;
    };

    // Empfangenen Stand vormerken. Liefert nach einem Wechsel der Bereitstellung die Turniere, deren neuer Stand älter ist als der
    // zuletzt empfangene. `gefuehrt`: Turniere, die dieser Rechner selbst führt, werden nicht genannt.
    QList<Aelter> merke(const QString &veranstaltung, const QString &bereitstellung, const Stand &s, const QList<int> &geaendert, bool voll,
                        const std::function<bool(int)> &gefuehrt);
    QList<Aelter> vergleiche(const Stand &s, const std::function<bool(int)> &gefuehrt);
    void vergiss();

    bool kennt(const QString &veranstaltung) const { return m_veranstaltung == veranstaltung && !m_bereitstellung.isEmpty(); }
    // Zahlungen, die nach einem Wechsel nicht mehr dabei waren: {zahlung, starter}
    const QList<QJsonObject> &vermissteZahlungen() const { return m_zahlungenVermisst; }
    void vergissVermisste() { m_zahlungenVermisst.clear(); }

private:
    QJsonArray starterMit(const QSet<int> &ids) const;
    void vermisseZahlungen(const QJsonArray &heute);

    QHash<int, Empfangen> m_turniere;
    QJsonArray m_starter, m_zahlungen;
    QList<QJsonObject> m_zahlungenVermisst;
    QString m_veranstaltung;
    QString m_bereitstellung;
};

// Gegen welchen Stand die Merklisten verglichen werden.
struct Vergleichsstand {
    const Veranstaltung &dort;
    QJsonObject netzstand;  // kNetzstand aus dem empfangenen Kopf
    QString rechner;        // eigene Kennung
    quint64 amtszeit = 0;   // des jetzigen Hauptrechners
    QString bereitstellung; // des jetzigen Hauptrechners

    // Vom jetzigen Hauptrechner bestätigt: Fehlt der Eintrag im gerade angewandten Stand, ist er nur noch nicht darin.
    bool hierBestaetigt(const QJsonObject &gemerkt) const;
    // Die Datei des Hauptrechners nennt je Rechner den letzten übernommenen Auftrag (Netzstand::checkins, ::teams): Bis dahin
    // ist alles darin angekommen, was danach geändert wurde, ist Absicht. „gesehen“: Bereitstellung, deren Stand den Eintrag
    // schon einmal enthielt. Stammt die Datei von dort oder später, ist er darin.
    bool schonEnthalten(const QJsonObject &gemerkt, const char *liste) const;
};

struct Checkinvergleich {
    QJsonArray fehlend; // Buchungen
    QJsonArray starter; // dazu, wie gemerkt
    QList<QJsonObject> bleiben;
};
Checkinvergleich vergleicheCheckins(const QList<QJsonObject> &gemerkt, const Vergleichsstand &s);

struct Zahlungsvergleich {
    QJsonArray fehlend;
    QJsonArray starter;
    int eigene = 0; // davon hier gebucht
    QList<QJsonObject> bleiben;
};
// Zahlungen werden nie gelöscht, nur zurückgenommen (eigene Buchung): Fehlt eine Kennung, fehlt die Buchung. Eigene stehen in
// der Merkliste, die übrigen hatte dieser Rechner empfangen (Empfangsverlauf).
Zahlungsvergleich vergleicheZahlungen(const QList<QJsonObject> &gemerkt, const QList<QJsonObject> &vermisst, const QSet<QString> &inPruefliste,
                                      const Vergleichsstand &s);

struct Turnierlistenvergleich {
    QJsonObject neu;   // fehlende Turniere je Nummer
    QJsonArray reihe;  // Nummern: die heutigen, dahinter die fehlenden
    QStringList titel; // der fehlenden
    QList<QJsonObject> bleiben;
};
// Der Netzstand der Datei nennt je Turnier, von welchen Rechnern es kam, auch wenn es dort später gelöscht wurde. Fehlt dieser
// Rechner, ist die Fassung älter als das Anlegen. Hauptrechner mit älterem Programm vermerken das nicht: Dann zählt, ob es da ist.
Turnierlistenvergleich vergleicheTurnierliste(const QList<QJsonObject> &gemerkt, const Vergleichsstand &s);

} // namespace tz
