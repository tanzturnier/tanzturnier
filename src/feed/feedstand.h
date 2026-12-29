// Versionen der Ergebnisdaten und ihre Dateien (docs/live-ergebnisdaten.md).
//
// FeedStand merkt sich je Dokument Version, Zeit und Prüfsumme des Inhalts. Nur
// ein neuer Inhalt erhöht die Version; was wegfällt, geht einmal als
// „withdrawn“ hinaus. Der Stand muss auf der Platte liegen, BEVOR die Dateien
// geschrieben werden: Sonst käme nach einem Absturz dieselbe Version mit
// anderem Inhalt. Ist er verloren, beginnt ein neuer `stream`, und der
// Empfänger verwirft, was er hat.
//
// schreibeFeed() darf in einem Arbeits-Thread laufen, der Rest rechnet nur.
#pragma once

#include "feed/feed.h"

#include <QByteArray>
#include <QDateTime>
#include <QStringList>

#include <map>
#include <optional>

namespace tz {

inline constexpr int kFeedFormat = 1;
inline constexpr const char *kFeedIndex = "index.json";

// Fertiger, noch nicht geschriebener Satz: nur Bytes, kein Verweis auf das Modell.
struct FeedPlan {
    QString zielordner;
    QString veranstaltung; // Kennung, `event`
    QString zugang;        // "public", "director"
    std::map<QString, QByteArray> dateien; // je Dokument eine, mit XML zwei; zuletzt gilt `index`
    QByteArray index;                      // index.json, wird immer als letzte geschrieben
    bool aufraeumen = false; // Dokumente dieser Veranstaltung löschen, die nicht in `behalten` stehen (alter `stream`)
    QStringList behalten;
};

struct FeedErgebnis {
    bool ok = false;
    QStringList dateien; // geschrieben, relativ zum Zielordner
    QString fehler;
};

class FeedStand {
public:
    // Neuer Stand mit zufälligem `stream`.
    static FeedStand neu();
    // nullopt: unlesbar oder anderes Format.
    static std::optional<FeedStand> lies(const QByteArray &json);
    QByteArray alsJson() const;
    QString stream() const { return m_stream; }

    // Vergibt Versionen für den aktuellen Satz und liefert alle Dateien.
    FeedPlan fuehreFort(const Veranstaltung &v, FeedZugang zugang, const std::vector<FeedDokument> &dokumente, const QDateTime &jetzt,
                        bool xml = false);

private:
    struct Eintrag {
        int version = 0;
        QByteArray pruefsumme; // hex, Inhalt mit Status, ohne Version und Zeit
        QString erstellt, status, art, kennung;
        QString code;             // Kennung der XML-Nachricht, auch wenn gerade keine geschrieben wird
        bool berichtigt = false;  // nach „official“ geändert
    };
    QString m_stream;
    std::map<QString, Eintrag> m_eintraege; // nach FeedDokument::name()
};

// Warum in diesen Ordner nicht geschrieben werden darf: Es liegen Daten einer
// anderen Veranstaltung darin oder des anderen Zugangs darin oder darüber, mit
// `auchDarunter` auch in Unterordnern (liest viele Ordner). Leer = in Ordnung.
QString feedOrdnerBelegt(const QString &ordner, const QString &veranstaltung, const QString &zugang, bool auchDarunter = true);

// Schreibt die Dateien des Plans, jede atomar, den Index zuletzt und nur, wenn
// alles davor gelungen ist.
FeedErgebnis schreibeFeed(const FeedPlan &plan);

QString feedZugangName(FeedZugang z); // "public", "director"

} // namespace tz
