// Liest die JSON-Antworten der WDSF-API v2 in die Strukturen aus wdsftypen.h und
// schreibt den Inhalt der schreibenden Anfragen.
//
// Nachsichtig: Die API schreibt Zahlen mal als Zahl, mal als Text; fehlende
// oder unbekannte Felder bleiben leer bzw. werden übergangen. Hart geprüft
// wird nur die Form (Liste oder Objekt): Passt sie nicht, ist die Antwort
// nicht von der WDSF-API und `ok` wird false.
#pragma once

#include "wdsftypen.h"

#include <QByteArray>
#include <QJsonValue>

namespace tz {

// Meldung der API (Medientyp „status“). `nummer` ist die messageId der v2:
// Nach ihr wird verzweigt, nie nach dem Text.
struct WdsfStatus {
    int code = 0;
    int nummer = 0;
    QString text;
    int id = 0; // Kennung des angelegten oder geänderten Eintrags, sonst 0
};
WdsfStatus liesWdsfStatus(const QByteArray &json);

QList<WdsfLand> liesWdsfLaender(const QByteArray &json, bool *ok = nullptr);
QList<WdsfAltersgruppe> liesWdsfAltersgruppen(const QByteArray &json, bool *ok = nullptr);
QList<WdsfStartpruefung> liesWdsfStartpruefungen(const QByteArray &json, bool *ok = nullptr);
QList<WdsfGruppe> liesWdsfGruppen(const QByteArray &json, bool *ok = nullptr);
WdsfGruppe liesWdsfGruppe(const QByteArray &json, bool *ok = nullptr);
QList<WdsfWettbewerb> liesWdsfWettbewerbe(const QByteArray &json, bool *ok = nullptr);
WdsfWettbewerb liesWdsfWettbewerb(const QByteArray &json, bool *ok = nullptr);
// `medientyp` (Content-Type der Antwort) entscheidet über Paar, Team oder Einzel.
QList<WdsfTeilnehmer> liesWdsfTeilnehmerliste(const QByteArray &json, const QByteArray &medientyp, bool *ok = nullptr);
WdsfTeilnehmer liesWdsfTeilnehmer(const QByteArray &json, const QByteArray &medientyp, bool *ok = nullptr);
QList<WdsfOffizieller> liesWdsfOffizielle(const QByteArray &json, bool *ok = nullptr);
WdsfOffizieller liesWdsfOffiziellen(const QByteArray &json, bool *ok = nullptr);
// Liste und Export haben dieselbe Form mit unterschiedlich vielen Feldern.
QList<WdsfPerson> liesWdsfPersonen(const QByteArray &json, bool *ok = nullptr);
WdsfPerson liesWdsfPerson(const QByteArray &json, bool *ok = nullptr);
QList<WdsfPaar> liesWdsfPaare(const QByteArray &json, bool *ok = nullptr);
WdsfPaar liesWdsfPaar(const QByteArray &json, bool *ok = nullptr);
QList<WdsfTeam> liesWdsfTeams(const QByteArray &json, bool *ok = nullptr);
WdsfTeam liesWdsfTeam(const QByteArray &json, bool *ok = nullptr);
QList<WdsfRanglistenplatz> liesWdsfRangliste(const QByteArray &json, const QByteArray &medientyp, bool *ok = nullptr);

// Inhalt der schreibenden Anfragen. In jeder Wertung steht „kind“ zuerst: Der
// Server erkennt daran die Art der Wertung, und .NET verlangt das Kennzeichen in
// der Voreinstellung vor allen anderen Feldern (Annahme, dass die WDSF so liest).
QByteArray schreibeWdsfTeilnehmer(const WdsfNeuerTeilnehmer &t);
QByteArray schreibeWdsfTeilnehmer(const WdsfTeilnehmeraenderung &t);
QByteArray schreibeWdsfOffiziellen(const WdsfNeuerOffizieller &o);
QByteArray schreibeWdsfWettbewerbStatus(const QString &status);
// Medientyp des Teilnehmers, z. B. „application/vnd.worlddancesport.participant.couple+json“.
QByteArray wdsfTeilnehmertyp(WdsfTeilnehmerart art);

// Bausteine, auch für Tests: Zahl als Zahl oder Text; Datum mit oder ohne Uhrzeit.
int wdsfZahl(const QJsonValue &w);
QDate wdsfDatum(const QJsonValue &w);

} // namespace tz
