#include "hoffnungsrundedialog.h"

#include "kern/engine.h"
#include "kern/formation.h"
#include "kern/rundenablauf.h"

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

#include <algorithm>

namespace tz {

namespace {

Hoffnungsrundenersatz &ersatz()
{
    static Hoffnungsrundenersatz e;
    return e;
}

} // namespace

void setzeHoffnungsrundenersatz(Hoffnungsrundenersatz e) { ersatz() = std::move(e); }

std::optional<Hoffnungsrundenwahl> frageHoffnungsrunde(QWidget *eltern, const Turnier &t, int ri, const Regelwerk &regeln,
                                                       const std::function<QString(const QString &)> &starterwort,
                                                       std::optional<Hoffnungsrundenwahl> bisher)
{
    const Hoffnungsrundenangebot a = hoffnungsrundenangebot(t, ri, regeln);
    if (ersatz())
        return ersatz()(a);
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    QDialog d(eltern);
    d.setWindowTitle(QObject::tr("Hoffnungsrunde"));
    auto *l = new QVBoxLayout(&d);
    auto *erklaerung = new QLabel(starterwort(QObject::tr("Wer nicht direkt weiterkommt, tanzt die Hoffnungsrunde. Die Besten daraus kommen "
                                                          "zu den direkt Qualifizierten in die nächste Runde.")), &d);
    erklaerung->setWordWrap(true);
    l->addWidget(erklaerung);

    // Angeboten wird nur, was keine Paare mit gleich vielen Kreuzen trennt; die Kreuzzahl am Schnitt steht dabei.
    std::vector<int> summen;
    {
        const std::vector<int> alle = kreuzsummenDerRunde(r), aktiv = aktiveStarter(t, r);
        for (std::size_t i = 0; i < alle.size() && i < r.startnummern.size(); ++i)
            if (std::find(aktiv.begin(), aktiv.end(), r.startnummern[i]) != aktiv.end())
                summen.push_back(alle[i]);
        std::sort(summen.rbegin(), summen.rend());
    }
    auto *form = new QFormLayout;
    auto *direkt = new QComboBox(&d);
    direkt->setObjectName(QStringLiteral("direkt"));
    direkt->setPlaceholderText(QObject::tr("bitte wählen"));
    for (int k : a.direkt)
        direkt->addItem(starterwort(QObject::tr("%1 Paare (ab %2 Kreuzen)")).arg(k)
                            .arg(static_cast<std::size_t>(k) <= summen.size() ? summen[static_cast<std::size_t>(k) - 1] : 0), k);
    direkt->setCurrentIndex(bisher ? direkt->findData(bisher->direkt) : -1);
    form->addRow(QObject::tr("Direkt weiter"), direkt);
    auto *auf = new QSpinBox(&d);
    auf->setObjectName(QStringLiteral("aufsteiger"));
    auf->setSpecialValueText(QObject::tr("bitte wählen"));
    auf->setRange(0, std::max(0, a.starter - 3));
    auf->setValue(bisher ? bisher->aufsteiger : 0);
    form->addRow(QObject::tr("Aus der Hoffnungsrunde weiter"), auf);
    l->addLayout(form);
    auto *folge = new QLabel(&d);
    folge->setObjectName(QStringLiteral("folge"));
    folge->setWordWrap(true);
    folge->setMinimumHeight(folge->fontMetrics().lineSpacing() * 4); // der Text wechselt, das Fenster nicht
    folge->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    l->addWidget(folge);
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    QPushButton *ok = knoepfe->button(QDialogButtonBox::Ok);
    ok->setText(QObject::tr("Hoffnungsrunde anlegen"));
    l->addWidget(knoepfe);

    const Ablaufbezug bezug = ablaufDesTurniers(t, regeln);
    const Phase *phase = bezug.ablauf ? bezug.ablauf->phase(a.phase) : nullptr;
    const auto pruefe = [&] {
        const int k = direkt->currentIndex() < 0 ? 0 : direkt->currentData().toInt();
        const int uebrige = a.starter - k;
        if (k > 0)
            auf->setMaximum(std::max(1, uebrige - 1)); // mindestens ein Paar scheidet aus
        const int n = auf->value();
        QString text;
        if (a.direkt.empty())
            text = starterwort(QObject::tr("Keine Hoffnungsrunde möglich: Es gibt keinen Schnitt ohne Kreuzgleichheit, der mindestens zwei Paare "
                                           "direkt weiterbringt und mindestens zwei übrig lässt."));
        else if (k == 0)
            text = starterwort(QObject::tr("Zur Wahl stehen nur Zahlen, die keine Paare mit gleich vielen Kreuzen trennen."));
        else {
            text = starterwort(QObject::tr("%1 Paare tanzen die Hoffnungsrunde.")).arg(uebrige);
            if (n > 0) {
                text += u' ' + (n == 1 ? QObject::tr("Jeder Wertungsrichter gibt je Tanz ein Kreuz.") : QObject::tr("Jeder Wertungsrichter gibt je Tanz %1 Kreuze.").arg(n)) + u'\n';
                const bool endrunde = phase && kreuzschnittZurEndrunde(*phase, k + n);
                text += starterwort(endrunde ? QObject::tr("Danach: Endrunde mit %1 Paaren.") : QObject::tr("Danach: Zwischenrunde mit %1 Paaren.")).arg(k + n)
                        + u' ' + QObject::tr("Bei Kreuzgleichheit in der Hoffnungsrunde können es mehr werden.");
            }
        }
        folge->setText(text);
        ok->setEnabled(k > 0 && n > 0);
    };
    QObject::connect(direkt, &QComboBox::currentIndexChanged, &d, pruefe);
    QObject::connect(auf, &QSpinBox::valueChanged, &d, pruefe);
    QObject::connect(knoepfe, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    QObject::connect(knoepfe, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    pruefe();
    d.resize(std::max(460, d.sizeHint().width()), d.sizeHint().height());
    if (d.exec() != QDialog::Accepted)
        return std::nullopt;
    return Hoffnungsrundenwahl{direkt->currentData().toInt(), auf->value()};
}

namespace {
Finalersatz &finalersatz()
{
    static Finalersatz e;
    return e;
}
} // namespace

void setzeFinalersatz(Finalersatz e) { finalersatz() = std::move(e); }

std::optional<int> frageFinale(QWidget *eltern, const Turnier &t, int ri, const Regelwerk &regeln,
                               const std::function<QString(const QString &)> &starterwort, int bisher)
{
    const Finalangebot a = finalangebot(t, ri, regeln);
    if (finalersatz())
        return finalersatz()(a);
    QDialog d(eltern);
    d.setWindowTitle(QObject::tr("Kleines und Großes Finale"));
    auto *l = new QVBoxLayout(&d);
    auto *erklaerung = new QLabel(starterwort(QObject::tr("Alle %1 Paare tanzen ein Finale. Zuerst das Kleine; dessen Sieger tanzt als Letzter auch im "
                                                          "Großen Finale mit. Das Verfahren muss den Teilnehmern vorher angesagt sein.")).arg(a.starter), &d);
    erklaerung->setWordWrap(true);
    l->addWidget(erklaerung);
    auto *form = new QFormLayout;
    auto *gross = new QComboBox(&d);
    gross->setObjectName(QStringLiteral("grossesFinale"));
    gross->setPlaceholderText(QObject::tr("bitte wählen"));
    for (int k : a.grosse)
        gross->addItem(k == a.vorschlag ? QObject::tr("%1 + 1 im Großen, %2 im Kleinen Finale (nach der Tabelle)").arg(k).arg(a.starter - k)
                                        : QObject::tr("%1 + 1 im Großen, %2 im Kleinen Finale").arg(k).arg(a.starter - k), k);
    gross->setCurrentIndex(gross->findData(bisher > 0 ? bisher : a.vorschlag));
    form->addRow(QObject::tr("Aufteilung"), gross);
    l->addLayout(form);
    if (std::find(a.grosse.begin(), a.grosse.end(), a.vorschlag) == a.grosse.end()) {
        auto *gleich = new QLabel(starterwort(a.grosse.empty()
                                                  ? QObject::tr("Keine Aufteilung möglich: Jede trennt Paare mit gleich vielen Kreuzen.")
                                                  : QObject::tr("Die Tabelle nennt %1 + 1 Paare, das würde Paare mit gleich vielen Kreuzen trennen. Zur Wahl stehen "
                                                                "nur Zahlen, die das nicht tun.").arg(a.vorschlag)), &d);
        gleich->setObjectName(QStringLiteral("hinweis"));
        gleich->setWordWrap(true);
        l->addWidget(gleich);
    }
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    QPushButton *ok = knoepfe->button(QDialogButtonBox::Ok);
    ok->setText(QObject::tr("Beide Finals anlegen"));
    l->addWidget(knoepfe);
    const auto pruefe = [&] { ok->setEnabled(gross->currentIndex() >= 0); };
    QObject::connect(gross, &QComboBox::currentIndexChanged, &d, pruefe);
    QObject::connect(knoepfe, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    QObject::connect(knoepfe, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    pruefe();
    d.resize(std::max(480, d.sizeHint().width()), d.sizeHint().height());
    if (d.exec() != QDialog::Accepted)
        return std::nullopt;
    return gross->currentData().toInt();
}

} // namespace tz
