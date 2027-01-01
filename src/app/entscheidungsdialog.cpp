#include "entscheidungsdialog.h"

#include "anzeigenamen.h"
#include "systemmeldung.h"

#include "kern/ajs.h"
#include "kern/rundenablauf.h"
#include "kern/satz.h"
#include "kern/verfahren.h"

#include <QButtonGroup>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QVBoxLayout>

namespace tz {

namespace {

Entscheidungsersatz &ersatz()
{
    static Entscheidungsersatz e;
    return e;
}

QString qs(const std::string &s) { return QString::fromStdString(s); }

} // namespace

void setzeEntscheidungsersatz(Entscheidungsersatz e) { ersatz() = std::move(e); }

std::optional<Entscheidungsantwort> frageEntscheidung(QWidget *eltern, const Ablaufentscheidung &e,
                                                      const QString &nachRunde)
{
    if (ersatz())
        return ersatz()(e);
    QDialog d(eltern);
    d.setWindowTitle(QObject::tr("Entscheidung der Turnierleitung"));
    auto *l = new QVBoxLayout(&d);
    // Ohne Runde davor: Wahl am Einstieg, die erste Option ist der Regelfall (kern/ablauf.h, entscheidungErsteRunde).
    QString text = nachRunde.isEmpty()
                       ? QObject::tr("Womit soll das Turnier beginnen? Regelfall ist: %1.").arg(qs(e.optionen.empty() ? std::string() : e.optionen.front().second))
                       : QObject::tr("Nach %1 sieht der Ablauf keine feste Folge vor. Bitte wählen, wie es weitergeht.").arg(nachRunde);
    if (!e.durch.empty())
        text += QStringLiteral("\n") + QObject::tr("Zuständig laut Regelwerk: %1").arg(qs(e.durch));
    auto *hinweis = new QLabel(text, &d);
    hinweis->setWordWrap(true);
    l->addWidget(hinweis);
    auto *gruppe = new QButtonGroup(&d);
    for (int i = 0; i < static_cast<int>(e.optionen.size()); ++i) {
        auto *b = new QRadioButton(qs(e.optionen[static_cast<std::size_t>(i)].second), &d);
        b->setObjectName(QStringLiteral("option_") + qs(e.optionen[static_cast<std::size_t>(i)].first));
        gruppe->addButton(b, i);
        l->addWidget(b);
    }
    l->addWidget(new QLabel(e.begruendungPflicht ? QObject::tr("Begründung (Pflicht, steht im Turnierbericht):")
                                                 : QObject::tr("Begründung (steht im Turnierbericht):"),
                            &d));
    auto *begruendung = new QPlainTextEdit(&d);
    begruendung->setObjectName(QStringLiteral("begruendung"));
    l->addWidget(begruendung);
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    QPushButton *ok = knoepfe->button(QDialogButtonBox::Ok);
    ok->setText(QObject::tr("Entscheiden"));
    l->addWidget(knoepfe);
    auto pruefe = [&] {
        ok->setEnabled(gruppe->checkedId() >= 0
                       && (!e.begruendungPflicht || !begruendung->toPlainText().trimmed().isEmpty()));
    };
    QObject::connect(gruppe, &QButtonGroup::idClicked, &d, pruefe);
    QObject::connect(begruendung, &QPlainTextEdit::textChanged, &d, pruefe);
    QObject::connect(knoepfe, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    QObject::connect(knoepfe, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    if (nachRunde.isEmpty() && gruppe->button(0))
        gruppe->button(0)->setChecked(true);
    pruefe();
    if (d.exec() != QDialog::Accepted || gruppe->checkedId() < 0)
        return std::nullopt;
    Entscheidungsantwort a;
    a.option = e.optionen[static_cast<std::size_t>(gruppe->checkedId())].first;
    a.begruendung = begruendung->toPlainText().trimmed().toStdString();
    return a;
}

std::optional<Abwaegungsantwort> frageAbwaegung(QWidget *eltern, const Punkteschnittabwaegung &x, const QString &text, const QString &name)
{
    QDialog d(eltern);
    d.setObjectName(QStringLiteral("abwaegung"));
    d.setWindowTitle(QObject::tr("Entscheidung der Chairperson"));
    auto *l = new QVBoxLayout(&d);
    auto *hinweis = new QLabel(text, &d);
    hinweis->setWordWrap(true);
    l->addWidget(hinweis);
    auto *gruppe = new QButtonGroup(&d);
    const auto wahl = [&](int paare, const QString &folge) {
        if (paare <= 0 || gruppe->button(paare))
            return;
        auto *b = new QRadioButton(folge, &d);
        b->setObjectName(QStringLiteral("weiter_%1").arg(paare));
        gruppe->addButton(b, paare);
        l->addWidget(b);
    };
    wahl(x.zuWenige, QObject::tr("%1 weiter: weniger als die Hälfte (%2)").arg(x.zuWenige).arg(x.mindest));
    wahl(x.zuViele, QObject::tr("%1 weiter: mehr als die Höchstzahl (%2)").arg(x.zuViele).arg(x.hoechstens));
    l->addWidget(new QLabel(QObject::tr("Begründung (Pflicht, steht im Turnierbericht):"), &d));
    auto *begruendung = new QLineEdit(&d);
    begruendung->setObjectName(QStringLiteral("begruendung"));
    l->addWidget(begruendung);
    l->addWidget(new QLabel(QObject::tr("Entschieden von (Pflicht):"), &d));
    auto *person = new QLineEdit(name, &d);
    person->setObjectName(QStringLiteral("person"));
    l->addWidget(person);
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    QPushButton *ok = knoepfe->button(QDialogButtonBox::Ok);
    ok->setText(QObject::tr("Entscheiden"));
    l->addWidget(knoepfe);
    const auto pruefe = [&] {
        ok->setEnabled(gruppe->checkedId() > 0 && !begruendung->text().trimmed().isEmpty() && !person->text().trimmed().isEmpty());
    };
    QObject::connect(gruppe, &QButtonGroup::idClicked, &d, pruefe);
    QObject::connect(begruendung, &QLineEdit::textChanged, &d, pruefe);
    QObject::connect(person, &QLineEdit::textChanged, &d, pruefe);
    QObject::connect(knoepfe, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    QObject::connect(knoepfe, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    pruefe();
    if (d.exec() != QDialog::Accepted || gruppe->checkedId() <= 0)
        return std::nullopt;
    return Abwaegungsantwort{gruppe->checkedId(), satz("%1 (entschieden von %2)", begruendung->text().trimmed().toStdString(),
                                                       person->text().trimmed().toStdString())};
}

bool legeNaechsteRundeMitEntscheidungAn(QWidget *eltern, Turnier &t, int ri, int anzahl, Rundenart art,
                                        const Regelwerk &regeln, const std::string &jetzt, std::string *fehler,
                                        const std::function<bool(const QString &, const QString &)> &frage)
{
    if (const std::string offen = uneingecheckteGesetzte(t, ri, regeln); !offen.empty() && (frage || (eltern && eltern->isVisible()))) {
        const QString titel = QObject::tr("Nächste Runde"), text = kernText(offen) + QStringLiteral("\n\n") + QObject::tr("Die Runde ohne sie anlegen?");
        if (!(frage ? frage(titel, text) : Systemmeldung::bestaetige(eltern, titel, text, QObject::tr("Runde anlegen")))) {
            if (fehler)
                fehler->clear();
            return false;
        }
    }
    const Ablaufentscheidung e = offeneEntscheidung(t, ri, anzahl, regeln);
    if (!e.noetig)
        return ri >= 0 && ri < static_cast<int>(t.runden.size()) && istAjsRunde(t.runden[static_cast<std::size_t>(ri)])
                   ? legeFolgerundeNachAjsAn(t, ri, anzahl, art, regeln, fehler)
                   : legeNaechsteRundeAn(t, ri, anzahl, art, regeln, fehler);
    const auto antwort = frageEntscheidung(eltern, e, anzeigeRunde(t, ri, regeln));
    if (!antwort) {
        if (fehler)
            fehler->clear();
        return false;
    }
    return legeNaechsteRundeNachEntscheidungAn(t, ri, anzahl, antwort->option, antwort->begruendung, jetzt, regeln,
                                               fehler);
}

} // namespace tz
