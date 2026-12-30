#include "chairfreigabe.h"

#include "systemmeldung.h"

#include "daten/chairkennwort.h"
#include "kern/ablauf.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/satz.h"
#include "kern/stammdaten.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QElapsedTimer>
#include <QFormLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>

#include <algorithm>
#include <map>

namespace tz {

namespace {

struct L {
    Q_DECLARE_TR_FUNCTIONS(ChairFreigabe)
};

constexpr qint64 kFreiMs = 10 * 60 * 1000;

std::map<int, QElapsedTimer> &frei() // Turnier → seit wann geöffnet
{
    static std::map<int, QElapsedTimer> m;
    return m;
}

QString frageKennwort(QWidget *eltern, const QString &text)
{
    if (chairKennwortErsatz())
        return chairKennwortErsatz()(text);
    bool ok = false;
    const QString k = QInputDialog::getText(eltern, L::tr("Kennwort der Chairperson"), text, QLineEdit::Password, QString(), &ok);
    return ok ? k : QString();
}

// DTV: Begründung für den neuen Papierzettel; leer = nicht öffnen.
QString fragePapierzettel(QWidget *eltern)
{
    const QString text = L::tr("Der Wertungsrichter hat diese Wertung am Gerät abgegeben und unterschrieben. Sie lässt sich nur mit seiner neuen Unterschrift ändern.\n\n"
                               "Am Gerät: im Schritt „Wertungen erfassen“ bei den Digis den Wertungsrichter wählen, dann „Korrektur …“.\n"
                               "Auf Papier: Der Wertungsrichter unterschreibt einen neuen Zettel, Sie tragen ihn hier ein. Das steht mit der Begründung im Turnierbericht.");
    if (chairKennwortErsatz())
        return chairKennwortErsatz()(text);
    QDialog d(eltern);
    d.setWindowTitle(L::tr("Wertung unterschrieben"));
    auto *form = new QFormLayout(&d);
    auto *hinweis = new QLabel(text);
    hinweis->setWordWrap(true);
    form->addRow(hinweis);
    auto *grund = new QLineEdit;
    form->addRow(L::tr("Begründung:"), grund);
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    QPushButton *ok = knoepfe->button(QDialogButtonBox::Ok);
    ok->setText(L::tr("Papierzettel eintragen"));
    ok->setEnabled(false);
    knoepfe->button(QDialogButtonBox::Cancel)->setDefault(true);
    QObject::connect(grund, &QLineEdit::textChanged, &d, [ok](const QString &t) { ok->setEnabled(!t.trimmed().isEmpty()); });
    QObject::connect(knoepfe, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    QObject::connect(knoepfe, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    form->addRow(knoepfe);
    d.setMinimumWidth(480);
    return d.exec() == QDialog::Accepted ? grund->text() : QString();
}

} // namespace

std::function<QString(const QString &)> &chairKennwortErsatz()
{
    static std::function<QString(const QString &)> f;
    return f;
}

void sperreChairFreigaben() { frei().clear(); }

bool chairFreigabe(QWidget *eltern, const Veranstaltung &v, Turnier &t, const Runde &r, int wrId)
{
    if (!wertungGesperrt(t, r, wrId))
        return true;
    if (verbandDesTurniers(t) == Verband::WDSF)
        return chairFreigabe(eltern, v, t);
    const QString grund = fragePapierzettel(eltern).trimmed();
    if (grund.isEmpty())
        return false;
    const auto runde = std::find_if(t.runden.begin(), t.runden.end(), [&r](const Runde &x) { return &x == &r; });
    if (runde == t.runden.end())
        return false;
    std::string wer;
    for (int id : runde->digitalAbgegeben)
        if (const Wertungsrichter *w = wrId == 0 || id == wrId ? findeWertungsrichter(v, id) : nullptr)
            wer += (wer.empty() ? "" : ", ") + w->kennung + " " + w->name;
    std::erase_if(runde->digitalAbgegeben, [wrId](int id) { return wrId == 0 || id == wrId; });
    vermerke(t, QDateTime::currentDateTime().toString(Qt::ISODate).toStdString(), "Korrektur",
             satz("%1: Die am Gerät unterschriebene Wertung von %2 wird durch einen neu unterschriebenen Papierzettel ersetzt. Begründung: %3",
                  rundenName(t, static_cast<int>(runde - t.runden.begin())), wer, grund.toStdString()));
    return true;
}

bool chairFreigabe(QWidget *eltern, const Veranstaltung &v, Turnier &t)
{
    if (verbandDesTurniers(t) != Verband::WDSF) // nur WDSF
        return true;
    if (const auto it = frei().find(t.id); it != frei().end() && it->second.elapsed() < kFreiMs)
        return true;
    if (!hatChairKennwort(v)) {
        const QString text = L::tr("Abgegebene Wertungen ändert bei WDSF-Turnieren nur die Chairperson. Sie hat für diese Veranstaltung noch kein Kennwort gesetzt; "
                                   "das geht im Menü „Turnier“ unter „Kennwort der Chairperson …“.");
        if (chairKennwortErsatz())
            chairKennwortErsatz()(text);
        else
            Systemmeldung::information(eltern, L::tr("Wertung gesperrt"), text);
        return false;
    }
    const int id = t.id;
    QString text = L::tr("Diese Wertung ist abgegeben. Ändern darf sie bei WDSF-Turnieren nur die Chairperson.\n\nKennwort der Chairperson:");
    for (int versuch = 0; versuch < 3; ++versuch) {
        const QString k = frageKennwort(eltern, text);
        if (k.isEmpty())
            return false;
        if (pruefeChairKennwort(v, k)) {
            frei()[id].start();
            vermerke(t, QDateTime::currentDateTime().toString(Qt::ISODate).toStdString(), "Chairperson",
                     satz("Abgegebene Wertungen zum Ändern geöffnet (Kennwort der Chairperson)."));
            return true;
        }
        text = L::tr("Das Kennwort stimmt nicht.\n\nKennwort der Chairperson:");
    }
    return false;
}

bool frageNeuesChairKennwort(QWidget *eltern, Veranstaltung &v)
{
    if (hatChairKennwort(v)) {
        const QString alt = frageKennwort(eltern, L::tr("Es ist schon ein Kennwort gesetzt. Bisheriges Kennwort der Chairperson:"));
        if (alt.isEmpty())
            return false;
        if (!pruefeChairKennwort(v, alt)) {
            Systemmeldung::warning(eltern, L::tr("Kennwort der Chairperson"), L::tr("Das Kennwort stimmt nicht."));
            return false;
        }
    }
    QDialog d(eltern);
    d.setWindowTitle(L::tr("Kennwort der Chairperson"));
    auto *form = new QFormLayout(&d);
    auto *text = new QLabel(L::tr("Die Chairperson gibt das Kennwort selbst ein, vor dem ersten WDSF-Turnier der Veranstaltung. Danach lassen sich abgegebene "
                                  "Wertungen bei WDSF-Turnieren nur noch damit ändern. Das Programm speichert es nicht im Klartext und kann es nicht anzeigen."),
                            &d);
    text->setWordWrap(true);
    form->addRow(text);
    auto *eins = new QLineEdit(&d), *zwei = new QLineEdit(&d);
    for (QLineEdit *e : {eins, zwei})
        e->setEchoMode(QLineEdit::Password);
    form->addRow(L::tr("Kennwort (mindestens %1 Zeichen):").arg(kChairMindestlaenge), eins);
    form->addRow(L::tr("Wiederholen:"), zwei);
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    QPushButton *ok = knoepfe->button(QDialogButtonBox::Ok);
    ok->setEnabled(false);
    for (QLineEdit *e : {eins, zwei})
        QObject::connect(e, &QLineEdit::textChanged, &d,
                         [=] { ok->setEnabled(eins->text().size() >= kChairMindestlaenge && eins->text() == zwei->text()); });
    QObject::connect(knoepfe, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    QObject::connect(knoepfe, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    form->addRow(knoepfe);
    if (d.exec() != QDialog::Accepted || !setzeChairKennwort(v, eins->text()))
        return false;
    sperreChairFreigaben();
    return true;
}

} // namespace tz
