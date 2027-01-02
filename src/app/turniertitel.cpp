#include "turniertitel.h"

#include "anzeigenamen.h"
#include "kern/regelfassung.h"

#include <QDate>
#include <QObject>
#include <QRegularExpression>
#include <QStringList>

namespace tz {

namespace {
QString qs(const std::string &s) { return QString::fromStdString(s); }
} // namespace

QString anzeigeTitel(const Turnier &t, int index)
{
    if (!t.titel.empty()) {
        const QString original = qs(t.titel).trimmed();
        const QDate d = QDate::fromString(qs(t.datum), Qt::ISODate);
        if (d.isValid()) {
            const QString tag = d.toString(QStringLiteral("dd.MM."));
            if (original.startsWith(tag)) {
                QString kurz = original.mid(tag.size()).trimmed();
                if (kurz.startsWith(QLatin1Char(',')))
                    kurz = kurz.mid(1).trimmed();
                if (!kurz.isEmpty())
                    return anzeigeBezeichnung(kurz);
            }
        }
        return anzeigeBezeichnung(original);
    }
    QStringList teile;
    const std::string art = artzusatz(t), turnierart = artImNamen(t);
    for (const std::string *s : {&art, &t.startgruppe, &t.startklasse, &turnierart})
        if (!s->empty())
            teile << qs(*s);
    return teile.isEmpty() ? QObject::tr("Turnier %1").arg(index + 1) : anzeigeBezeichnung(teile.join(QLatin1Char(' ')));
}

QString anzeigeTitelMitForm(const Veranstaltung &v, const Turnier &t, int index)
{
    const QString titel = anzeigeTitel(t, index);
    if (verbandDesTurniers(t) != Verband::WDSF || t.turnierform.empty()) // nur WDSF
        return titel;
    QString form = qs(t.turnierform);
    for (const Wettbewerbsart &w : regelnDesTurniers(v, t).wettbewerbsarten)
        if (const Turnierform *f = w.name == t.wettbewerbsart ? w.turnierform(t.turnierform) : nullptr)
            form = qs(f->name);
    QString kurz = form;
    if (kurz.startsWith(QStringLiteral("WDSF ")))
        kurz.remove(0, 5);
    const bool genannt = titel.contains(kurz, Qt::CaseInsensitive) || titel.contains(qs(t.turnierform), Qt::CaseInsensitive);
    return genannt ? titel : titel + QStringLiteral(" (%1)").arg(form);
}

QString turnierNavigationsTitel(const Turnier &t, int i)
{
    const QString original = anzeigeTitel(t, i).trimmed();
    static const QRegularExpression datumImTitel(QStringLiteral(R"(^\s*\d{1,2}\.\d{1,2}\.,?\s*)"));
    QString bereinigt = original;
    const QString result = bereinigt.replace(datumImTitel, QString()).trimmed();
    return result.isEmpty() ? original : result;
}

QString turnierSuchtext(const Turnier &t, int i)
{
    return turnierNavigationsTitel(t, i) + QLatin1Char(' ') + anzeigeTitel(t, i) + QLatin1Char(' ')
           + QString::fromStdString(t.turnierNummer) + QLatin1Char(' ') + QString::fromStdString(t.wdsfNummer);
}

} // namespace tz
