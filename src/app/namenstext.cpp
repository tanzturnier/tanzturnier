#include "namenstext.h"

#include "sprache.h"

#include "kern/paarsperre.h"
#include "kern/stammdaten.h"

#include <QCoreApplication>
#include <QDate>
#include <QObject>

#include <algorithm>

namespace tz {

QString personText(const Person &p)
{
    return (QString::fromStdString(p.vorname) + QLatin1Char(' ') + QString::fromStdString(p.nachname)).trimmed();
}

Person personAus(const QString &text)
{
    const QString t = text.simplified();
    const qsizetype i = t.lastIndexOf(QLatin1Char(' '));
    Person p;
    if (i < 0) {
        p.nachname = t.toStdString();
    } else {
        p.vorname = t.left(i).toStdString();
        p.nachname = t.mid(i + 1).toStdString();
    }
    return p;
}

QString paarName(const Starter &s)
{
    const QString name = QString::fromStdString(anzeigename(s));
    return name.isEmpty() ? QObject::tr("(ohne Namen)") : name;
}

std::vector<const Wertungsrichter *> richterDerRunde(const Veranstaltung &v, const Turnier &t, const Runde &r)
{
    std::vector<const Wertungsrichter *> l;
    for (int id : effektiveWertungsrichter(t, r))
        l.push_back(findeWertungsrichter(v, id));
    return l;
}

QString kennungText(const std::vector<const Wertungsrichter *> &richter, int spalte)
{
    const Wertungsrichter *w = spalte >= 0 && spalte < static_cast<int>(richter.size())
                                   ? richter[static_cast<size_t>(spalte)]
                                   : nullptr;
    return QString::fromStdString(w && !w->kennung.empty() ? w->kennung : wrKennung(spalte));
}

QString richterName(const std::vector<const Wertungsrichter *> &richter, int spalte)
{
    const Wertungsrichter *w = spalte >= 0 && spalte < static_cast<int>(richter.size())
                                   ? richter[static_cast<size_t>(spalte)]
                                   : nullptr;
    return w ? QString::fromStdString(w->name) : QString();
}

QString richterAnzeige(const Veranstaltung &v, const Turnier *t, const Runde *r, int id)
{
    const std::vector<int> wr = t && r ? effektiveWertungsrichter(*t, *r) : std::vector<int>{};
    const auto it = std::find(wr.begin(), wr.end(), id);
    if (it == wr.end()) { // gehört nicht (mehr) zu dieser Runde, etwa Ersatz ab der nächsten
        const Wertungsrichter *w = findeWertungsrichter(v, id);
        return w ? QString::fromStdString(w->kennung + " " + w->name) : QStringLiteral("?");
    }
    const auto richter = richterDerRunde(v, *t, *r);
    const int i = static_cast<int>(it - wr.begin());
    return kennungText(richter, i) + QLatin1Char(' ') + richterName(richter, i);
}

QString nameMitSperre(const Starter &s)
{
    return istGesperrt(s) ? QCoreApplication::translate("tz::AblaufSeite", "%1 (gesperrt)").arg(paarName(s)) : paarName(s);
}

QString tagFilterText(const std::string &iso)
{
    const QDate d = QDate::fromString(QString::fromStdString(iso), Qt::ISODate);
    return d.isValid() ? anzeigeLocale().toString(d, datumsmuster(QStringLiteral("ddd dd.MM."))) : QString::fromStdString(iso);
}

QString sonderstartName(Sonderstart s)
{
    switch (s) {
    case Sonderstart::Keine: break;
    case Sonderstart::MittanzenderSieger: return QObject::tr("mittanzender Sieger");
    case Sonderstart::Aufsteiger: return QObject::tr("Aufsteiger");
    }
    return QObject::tr("ohne Besonderheit");
}

QString sonderstartZusatz(Sonderstart s)
{
    return s == Sonderstart::Keine ? QString() : QStringLiteral(" (") + sonderstartName(s) + u')';
}

} // namespace tz
