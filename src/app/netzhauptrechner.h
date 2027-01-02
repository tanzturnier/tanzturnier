// Die Hauptrechnerseite des Netzbetriebs: den Stand in Teilen verteilen, Aufträge der Arbeitsplätze prüfen und übernehmen.
// Gehört fest zu einem Netzbetrieb und lebt so lange wie er, auch über mehrere Bereitstellungen. Knoten, Einstellungen und
// offene Check-ins liegen dort, und alle Signale kommen von ihm: Die Empfänger speichern und verteilen schon im Signal, darum
// zählt in jeder Methode die Reihenfolge, und die Veranstaltung ist danach neu zu holen.
#pragma once

#include "netzauftrag.h"

#include <QByteArray>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QSet>
#include <QString>

class QElapsedTimer;

namespace tz {

class Netzbetrieb;

class Hauptrechnerseite {
public:
    explicit Hauptrechnerseite(Netzbetrieb &n) : m_n(n) {}
    Hauptrechnerseite(const Hauptrechnerseite &) = delete;
    Hauptrechnerseite &operator=(const Hauptrechnerseite &) = delete;

    void beginne(const Veranstaltung &v); // neue Bereitstellung, noch nichts verteilt
    void verteile(const Veranstaltung &v); // beim ersten Mal ganz, danach nur geänderte Teile
    QByteArray basis() const; // verteilter Stand, gepackt
    const QJsonObject &netzstand() const { return m_netzHuelle; }
    bool haeltZurueck() const { return !m_hinweisGegeben.isEmpty(); } // hier geändert, aber fremd gesperrt

    QString pruefe(netz::Auftrag &a);
    Auftragsumfeld auftragsumfeld(const Veranstaltung &v, const QString &absender) const;
    void uebernimm(const netz::Aenderung &a);
    void merkeNetzstand(int turnierId, const QString &rechner, const QString &summe);

private:
    void verteileTeile(const QJsonObject &doc, bool erzwingen);
    void verteileVollstaendig(const QJsonObject &doc, const QJsonObject &kopf, const QMap<int, QJsonObject> &teile, const QElapsedTimer &uhr);
    void zaehleKopfausschnitte(const QJsonObject &kopf);
    void meldeNichtVerteilt(int turnierId, const QJsonObject &teil, const QString &inhaber);
    void fremdeZahlung(const netz::Aenderung &a);
    void fremderCheckin(const netz::Aenderung &a);
    void fremderKopfteil(const netz::Aenderung &a);
    void fremdesTurnier(int id, const netz::Aenderung &a);
    bool trageOffeneCheckinsNach(Turnier &t, const QJsonArray &kennt); // kennt: Kennungen, die schon darin sind
    void meldeDoppelteNummer(int id);

    Netzbetrieb &m_n;
    QHash<QString, QByteArray> m_verteilt;       // Teil -> zuletzt verteilter Inhalt (kompaktes JSON)
    QSet<int> m_hinweisGegeben;                  // fremd gesperrt, schon gemeldet
    QHash<QString, QByteArray> m_kopfVonAuftrag; // zuletzt aus einem kopf:-Auftrag angewendeter Ausschnitt
    bool m_kopfErneut = false;                   // den Kopf beim nächsten Verteilen auch unverändert senden
    QJsonObject m_netzHuelle;                    // Netzstand bei der Bereitstellung, geht mit jedem Kopf hinaus
    QSet<int> m_doppelteNummer;                  // Turnierauftrag mit anderweitig vergebener Nummer angenommen
};

} // namespace tz
