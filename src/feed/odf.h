// Ergebnisdaten als XML-Nachrichten im Aufbau des Olympic Data Feed (docs/live-ergebnisdaten.md,
// Abschnitt „XML-Nachrichten“): je Runde DT_RESULT, je Turnier DT_RANKING. Nur Umsetzung eines fertigen
// FeedDokument, mit denselben Versionen und derselben Freigabe; eigene Regeln zur Freigabe gibt es hier nicht.
//
// Kopf und Elemente folgen den veröffentlichten Grundlagen. Für Standard und Latein gibt es dort nur die
// Disziplincodes, darum sind Wettbewerbs-, Phasen- und Wertungscodes hier festgelegt.
#pragma once

#include "feed/feed.h"

#include <QByteArray>
#include <QDateTime>

namespace tz {

struct OdfKopf {
    QString veranstaltung; // Kennung, daraus CompetitionCode
    int version = 1;
    QDateTime erstellt;
    bool test = false;
    bool berichtigt = false; // eine frühere Fassung war schon OFFICIAL
};

// RSC mit 34 Zeichen; leer = dieses Dokument hat keine Nachricht (Startliste, weder Standard noch Latein).
QString odfCode(const FeedDokument &d);
// `code`: odfCode, bei zurückgezogenen Dokumenten der zuletzt benutzte.
QByteArray odfNachricht(const FeedDokument &d, const QString &code, const OdfKopf &k);
// Lebenszeichen (DT_KA), solange nichts anderes hinausgeht; `version` und `berichtigt` gelten hier nicht.
QByteArray odfLebenszeichen(const OdfKopf &k);
// Stammt die Datei von diesem Programm und dieser Veranstaltung?
bool istOdfNachrichtVon(const QByteArray &xml, const QString &veranstaltung);

} // namespace tz
