// Fachliche Prüfung der Aufträge eines Arbeitsplatzes am Hauptrechner, bevor sie eingeordnet werden. Rechnet nur: Angenommenes
// anwenden, buchen und melden übernimmt der Netzbetrieb. Getestet in tst_netzteile. Ein leerer Text heißt: einverstanden.
#pragma once

#include "kern/checkin.h"
#include "kern/modell.h"
#include "netz/aenderungsprotokoll.h"
#include "netz/sperrverwaltung.h"

#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>

namespace tz {

// Was der Hauptrechner im Augenblick der Prüfung weiß.
struct Auftragsumfeld {
    const Veranstaltung &dort;
    QList<netz::Sperre> sperren;
    QString hauptrechner;     // eigene Kennung
    quint64 amtszeit = 0;     // des laufenden Protokolls
    bool darfFuehren = false; // der Absender darf Turniere führen
};

struct Turnierpruefung {
    QSet<int> &doppelteNummer;        // Turniere, deren Auftrag trotz anderweitig vergebener Nummer angenommen ist
    QList<Checkinbuchung> nachtragen; // am Hauptrechner eingecheckt, fehlt im Auftrag
};

QStringList nachmeldungGesperrtBei(const Auftragsumfeld &u, const Checkinbuchung &b);
QString pruefeCheckinauftrag(const Auftragsumfeld &u, const netz::Auftrag &a);
// Hebt den erwarteten Bereichsstand auf, wenn der Auftrag vor einem Neustart des Hauptrechners begonnen wurde.
QString pruefeTurnierauftrag(const Auftragsumfeld &u, int id, netz::Auftrag &a, Turnierpruefung &erg);
QString pruefeKopfauftrag(const Auftragsumfeld &u, const netz::Auftrag &a);

} // namespace tz
