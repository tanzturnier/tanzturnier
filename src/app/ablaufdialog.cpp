#include "ablaufdialog.h"

#include "namenstext.h"
#include "anzeigenamen.h"
#include "seiten.h"
#include "starterbezeichnung.h"

#include "kern/auslosung.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"

#include <QFormLayout>
#include <QLabel>

namespace tz {

QString titelVon(const Veranstaltung &v, const Turnier &t)
{
    for (std::size_t i = 0; i < v.turniere.size(); ++i)
        if (v.turniere[i].id == t.id)
            return anzeigeTitel(t, static_cast<int>(i));
    return QString::fromStdString(t.titel);
}

Ablaufdialog::Ablaufdialog(Ablaufzugriff zugriff, QWidget *eltern) : QDialog(eltern), m_zugriff(std::move(zugriff)) {}

Runde *Ablaufdialog::runde() const
{
    Turnier *t = turnier();
    if (!t || t->ablauf.runde < 0 || t->ablauf.runde >= static_cast<int>(t->runden.size()))
        return nullptr;
    return &t->runden[static_cast<std::size_t>(t->ablauf.runde)];
}

QString Ablaufdialog::wrName(int id) const { return richterAnzeige(v(), turnier(), runde(), id); }

QString Ablaufdialog::regelsatz(const std::string &deutsch) const
{
    const Turnier *t = turnier();
    return t ? regelText(v(), *t, kernText(deutsch)) : kernText(deutsch);
}

QString Ablaufdialog::nummerMitName(const Turnier &t, int startnummer, int abstand) const
{
    const Starter *s = starterMitNummer(v(), t, startnummer);
    return QString::number(startnummer) + QString(abstand, QLatin1Char(' ')) + (s ? paarName(*s) : QString());
}

void Ablaufdialog::direktHinweis(QFormLayout *form)
{
    const Turnier *t = turnier();
    const std::vector<int> direkt = t ? direktQualifizierte(*t, t->ablauf.runde) : std::vector<int>{};
    if (direkt.empty())
        return;
    QStringList l;
    for (int nr : direkt)
        l << QString::number(nr);
    auto *h = new QLabel(tr("Direkt qualifiziert und deshalb nicht in der Liste: Nr. %1. Einen Ausfall dort nach dem Anlegen der nächsten Runde vermerken.")
                             .arg(l.join(QStringLiteral(", "))), this);
    h->setObjectName(QStringLiteral("direktHinweis"));
    h->setWordWrap(true);
    form->addRow(h);
}

} // namespace tz
