#include "turnierfilter.h"

#include "sprache.h"

#include <QCoreApplication>
#include <QDate>
#include <QLocale>
#include <QRegularExpression>

namespace tz {

bool Turnierfilter::aktiv() const
{
    return !text.isEmpty() || tag || flaeche != kAlleFlaechen;
}

bool Turnierfilter::passt(const QString &turniertag, int turnierflaeche, const QString &suchtext) const
{
    const bool tagPasst = !tag || turniertag == *tag;
    const bool flaechePasst = flaeche < 0
                              || (flaeche == kOhneFlaeche ? !bekannteFlaechen.contains(turnierflaeche) : turnierflaeche == flaeche);
    return tagPasst && flaechePasst && (text.isEmpty() || suchtext.contains(text, Qt::CaseInsensitive));
}

QSet<int> flaechenIds(const Veranstaltung &v)
{
    QSet<int> ids;
    for (const Flaeche &fl : v.flaechen)
        ids.insert(fl.id);
    return ids;
}

namespace {

// Tageszeile kurz: „Sa 19.12. · 45“, gefiltert „Sa 19.12. · 3 von 45“.
QString tagesZeile(const QString &tag, int sichtbar, int gesamt, bool gefiltert)
{
    const QDate d = QDate::fromString(tag, Qt::ISODate);
    QString datum = QCoreApplication::translate("tz::Hauptfenster", "Ohne Datum");
    if (d.isValid()) {
        const QLocale gebiet = anzeigeLocale();
        QString wochentag = gebiet.dayName(d.dayOfWeek(), QLocale::ShortFormat);
        if (wochentag.endsWith(QLatin1Char('.')))
            wochentag.chop(1);
        datum = wochentag + QLatin1Char(' ') + gebiet.toString(d, datumsmuster(QStringLiteral("dd.MM.")));
    }
    const QString anzahl = gefiltert ? QCoreApplication::translate("tz::Hauptfenster", "%1 von %2").arg(sichtbar).arg(gesamt)
                                     : QString::number(gesamt);
    return datum + QStringLiteral(" · ") + anzahl;
}

} // namespace

QString gruppenZeile(const QString &schluessel, int sichtbar, int gesamt, bool gefiltert)
{
    if (schluessel == QLatin1String("laeuft"))
        return QCoreApplication::translate("tz::Hauptfenster", "Läuft");
    if (schluessel == QLatin1String("naechste"))
        return QCoreApplication::translate("tz::Hauptfenster", "Als Nächstes");
    if (schluessel == QLatin1String("erledigt"))
        return QCoreApplication::translate("tz::Hauptfenster", "Erledigt · %1").arg(sichtbar);
    return tagesZeile(schluessel, sichtbar, gesamt, gefiltert);
}

QString turnierlistenKopf(int sichtbar, int gesamt, bool gefiltert)
{
    return !gefiltert ? QCoreApplication::translate("tz::Hauptfenster", "TURNIERE (%1)").arg(gesamt)
                      : QCoreApplication::translate("tz::Hauptfenster", "TURNIERE (%1 von %2)").arg(sichtbar).arg(gesamt);
}

void ergaenzeTurniertageAusTiteln(Veranstaltung &v)
{
    QDate veranstaltungsdatum = QDate::fromString(QString::fromStdString(v.datumVon), Qt::ISODate);
    if (!veranstaltungsdatum.isValid())
        veranstaltungsdatum = QDate::currentDate();
    const std::string rueckfall = veranstaltungsdatum.toString(Qt::ISODate).toStdString();
    const QRegularExpression muster(QStringLiteral(R"(^\s*(\d{1,2})\.(\d{1,2})\.)"));
    for (Turnier &t : v.turniere) {
        if (!t.datum.empty())
            continue;
        const auto match = muster.match(QString::fromStdString(t.titel));
        const QDate datum = match.hasMatch()
                                ? QDate(veranstaltungsdatum.year(), match.captured(2).toInt(), match.captured(1).toInt())
                                : QDate();
        t.datum = datum.isValid() ? datum.toString(Qt::ISODate).toStdString() : rueckfall;
    }
}

} // namespace tz
