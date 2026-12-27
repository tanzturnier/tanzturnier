#include "assistentsperre.h"

#include "daten/speicher.h"

#include <QJsonArray>
#include <QJsonObject>

namespace tz {

namespace {

// `neu` beginnt mit allem aus `alt` in derselben Folge.
bool nurAngehaengt(const QJsonArray &alt, const QJsonArray &neu)
{
    if (neu.size() < alt.size())
        return false;
    for (qsizetype i = 0; i < alt.size(); ++i)
        if (alt.at(i) != neu.at(i))
            return false;
    return true;
}

} // namespace

QString gesperrteAenderung(const Veranstaltung &vorher, const Veranstaltung &nachher, Assistentbereich b, const std::string &ruecknahme)
{
    const QJsonObject alt = nachJson(vorher), neu = nachJson(nachher);
    const QString vorlagen = QStringLiteral("videovorlagen"), wahl = QStringLiteral("videovorlage"), protokoll = QStringLiteral("assistentProtokoll");
    QStringList felder = alt.keys() + neu.keys();
    felder.removeDuplicates();
    for (const QString &f : std::as_const(felder)) {
        if (alt.value(f) == neu.value(f))
            continue;
        if (f == protokoll && nurAngehaengt(alt.value(f).toArray(), neu.value(f).toArray()))
            continue;
        if (b == Assistentbereich::Video && f == vorlagen) {
            QJsonArray a = alt.value(f).toArray();
            if (!ruecknahme.empty())
                for (qsizetype i = a.size() - 1; i >= 0; --i)
                    if (a.at(i).toObject().value(QStringLiteral("kennung")).toString().toStdString() == ruecknahme)
                        a.removeAt(i);
            if (ruecknahme.empty() ? nurAngehaengt(a, neu.value(f).toArray()) : a == neu.value(f).toArray())
                continue;
        }
        // Mit der ersten Vorlage erscheint auch die Wahl im JSON, leer: „nichts gewählt“ wie zuvor.
        if (b == Assistentbereich::Video && f == wahl && alt.value(f).toString() == neu.value(f).toString())
            continue;
        return f;
    }
    return {};
}

} // namespace tz
