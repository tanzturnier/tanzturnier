#include "startnummerndialog.h"

#include "anzeigenamen.h"
#include "seiten.h"
#include "systemmeldung.h"
#include "kern/stammdaten.h"

#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

#include <algorithm>

namespace tz {

StartnummernvergabeDialog::StartnummernvergabeDialog(const Veranstaltung &v, const QString &sicherung, QWidget *eltern)
    : QDialog(eltern)
{
    setWindowTitle(tr("Startnummern vergeben"));
    const bool jeTurnier = v.startnummernModus == StartnummernModus::JeTurnier;
    auto *l = new QVBoxLayout(this);
    const auto absatz = [&](const QString &text, const char *art) {
        auto *a = new QLabel(text, this);
        if (art)
            a->setObjectName(QLatin1String(art));
        a->setWordWrap(true);
        l->addWidget(a);
        return a;
    };
    QString regel = v.startnummernModus == StartnummernModus::Einheitlich
                        ? tr("Ein Starter bekommt in allen Turnieren dieselbe Nummer.")
                    : jeTurnier ? tr("Jedes Turnier wird für sich nummeriert; WDSF-Turniere beginnen bei %1.").arg(kWdsfStartnummerVon)
                                : tr("Ein Starter bekommt am selben Turniertag überall dieselbe Nummer.");
    if (!jeTurnier)
        regel += QLatin1Char(' ')
                 + tr("Paare, Einzelstarter und Teams werden getrennt gezählt; ein Paar und ein Solist können dieselbe Nummer tragen.")
                 + QLatin1Char(' ')
                 + (v.startnummernWdsfZuerst
                        ? tr("Nummern von %1 bis %2 bekommen zuerst die Starter der WDSF-Turniere, alle übrigen zählen ab %3. Wo niemand ein "
                             "WDSF-Turnier tanzt, beginnt die Zählung bei 1.")
                              .arg(kWdsfStartnummerVon)
                              .arg(kWdsfStartnummerBis)
                              .arg(v.startnummernUebrigeAb)
                        : tr("WDSF-Turniere haben keinen Vorrang bei den dreistelligen Nummern."));
    if (v.startnummernDreistellig)
        regel += QLatin1Char(' ')
                 + tr("Statt bei 1 oder %1 beginnt die Zählung bei %2, wenn die Nummern bis %3 für alle reichen.")
                       .arg(kWdsfStartnummerVon)
                       .arg(kDreistelligVon)
                       .arg(kDreistelligBis);
    m_regel = regel;
    absatz(regel + QLatin1Char(' ') + tr("Nummeriert wird in der Reihenfolge der Starterliste."), nullptr);
    absatz(tr("Diese Einstellungen ändern Sie unter „Veranstaltung“, Zeile „Startnummern“."), "hinweis");

    m_vorschau = new QLabel(this);
    m_vorschau->setWordWrap(true);
    m_vorschau->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    m_vorschau->setMargin(8);
    auto *rollen = new QScrollArea(this);
    rollen->setWidgetResizable(true);
    rollen->setWidget(m_vorschau);
    rollen->setMinimumHeight(130);
    l->addWidget(rollen, 1);
    m_warnung = absatz(QString(), "warnung");

    absatz(tr("Alle bisherigen Nummern werden ersetzt, auch die aus der ESV oder von der WDSF übernommenen. Schon gedruckte "
              "Startnummern und Listen gelten dann nicht mehr. Eingecheckte Starter und Starter begonnener Turniere behalten ihre "
              "Nummer.")
               + QLatin1Char(' ') + sicherung,
           "hinweis");
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    m_vergeben = knoepfe->button(QDialogButtonBox::Ok);
    m_vergeben->setText(tr("Vergeben"));
    // Die Eingabetaste soll nicht aus Versehen alles neu nummerieren.
    m_vergeben->setAutoDefault(false);
    m_vergeben->setDefault(false);
    knoepfe->button(QDialogButtonBox::Cancel)->setDefault(true);
    connect(knoepfe, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &QDialog::reject);
    l->addWidget(knoepfe);
    resize(560, 460);

    Veranstaltung probe; // nur, was die Vergabe braucht, ohne Layouts und Bilder
    probe.datumVon = v.datumVon;
    probe.startnummernModus = v.startnummernModus;
    probe.startnummernWdsfZuerst = v.startnummernWdsfZuerst;
    probe.startnummernUebrigeAb = v.startnummernUebrigeAb;
    probe.startnummernDreistellig = v.startnummernDreistellig;
    probe.starter = v.starter;
    probe.turniere = v.turniere;
    zeige(std::move(probe));
    knoepfe->button(QDialogButtonBox::Cancel)->setFocus();
}

void StartnummernvergabeDialog::zeige(Veranstaltung p)
{
    const Nummernvergabe e = vergebeStartnummern(p);
    m_vergeben->setEnabled(e.fehler.empty() && !e.kreise.empty());
    m_warnung->hide();
    if (!e.fehler.empty()) {
        m_vorschau->setText(tr("So ist keine Vergabe möglich."));
        m_warnung->setText(kernText(e.fehler));
        m_warnung->show();
        return;
    }
    if (e.kreise.empty()) {
        m_vorschau->setText(tr("Noch ist niemand gemeldet."));
        return;
    }
    const auto bereich = [](const Nummernbereich &b) {
        return b.von == 0      ? QString()
               : b.von == b.bis ? tr(" (Nr. %1)").arg(b.von)
                                : tr(" (Nr. %1)").arg(QStringLiteral("%1–%2").arg(b.von).arg(b.bis));
    };
    QStringList zeilen;
    for (const Nummernkreisergebnis &k : e.kreise) {
        QString kopf = k.turnier >= 0 ? anzeigeTitel(p.turniere[static_cast<size_t>(k.turnier)], k.turnier)
                       : k.art == StarterArt::Paar   ? tr("Paare")
                       : k.art == StarterArt::Einzel ? tr("Einzelstarter")
                                                     : tr("Teams");
        if (!k.tag.empty())
            kopf = tagFilterText(k.tag) + QStringLiteral(", ") + kopf;
        QStringList teile;
        if (k.wdsf.anzahl > 0)
            teile << tr("%1 mit WDSF-Turnier").arg(k.wdsf.anzahl) + bereich(k.wdsf);
        if (k.uebrige.anzahl > 0)
            teile << (k.wdsf.anzahl > 0 ? tr("%1 übrige") : tr("%1 Starter")).arg(k.uebrige.anzahl) + bereich(k.uebrige);
        if (k.behalten > 0)
            teile << tr("davon behalten %1 ihre Nummer").arg(k.behalten);
        zeilen << kopf + QStringLiteral(": ") + teile.join(QStringLiteral(", "));
    }
    m_vorschau->setText(zeilen.join(QLatin1Char('\n')));
    int verstoesse = 0;
    for (const Turnier &t : p.turniere)
        verstoesse += wdsfNummernHinweis(p, t).empty() ? 0 : 1;
    if (verstoesse == 0)
        return;
    QString text = tr("In %1 WDSF-Turnier(en) lägen Nummern außerhalb %2 bis %3; dort sind sie nicht zulässig.")
                       .arg(verstoesse)
                       .arg(kWdsfStartnummerVon)
                       .arg(kWdsfStartnummerBis)
                   + QLatin1Char(' ');
    text += p.startnummernWdsfZuerst || p.startnummernModus == StartnummernModus::JeTurnier
                ? tr("Das betrifft Starter, die ihre Nummer behalten. Ihre Nummern danach in der Startliste ändern.")
                : tr("Abhilfe: Abbrechen und unter „Veranstaltung“ die Nummern bis %1 zuerst an die Starter der WDSF-Turniere vergeben.")
                      .arg(kWdsfStartnummerBis);
    m_warnung->setText(text);
    m_warnung->show();
}

QString StartnummernvergabeDialog::inhalt() const { return m_regel + m_vorschau->text() + m_warnung->text(); }

QStringList nummernHinweise(const Veranstaltung &v)
{
    // Ein Widerspruch zwischen zwei Turnieren steht nur einmal da, mit beiden Titeln.
    QList<std::pair<QStringList, QString>> zeilen;
    for (int i = 0; i < static_cast<int>(v.turniere.size()); ++i) {
        const Turnier &t = v.turniere[static_cast<size_t>(i)];
        for (const std::string &h : {nummernkonfliktHinweis(v, t), wdsfNummernHinweis(v, t)}) {
            if (h.empty())
                continue;
            const QString text = kernText(h);
            const auto z = std::find_if(zeilen.begin(), zeilen.end(), [&](const auto &x) { return x.second == text; });
            if (z == zeilen.end())
                zeilen.append({QStringList{anzeigeTitel(t, i)}, text});
            else
                z->first << anzeigeTitel(t, i);
        }
    }
    QStringList l;
    for (const auto &[titel, text] : zeilen)
        l << titel.join(QStringLiteral("; ")) + QStringLiteral(": ") + text;
    return l;
}

namespace {
QString trd(const char *text) { return QCoreApplication::translate("tz::StartnummernvergabeDialog", text); }
} // namespace

QString wdsfUmnummernText(const Veranstaltung &v, const Turnier &t, int starterId, int neu)
{
    const Starter *s = findeStarter(v, starterId);
    const Meldung *m = meldungVon(t, starterId);
    QString text = trd(QT_TRANSLATE_NOOP("tz::StartnummernvergabeDialog",
                                         "%1 hat die Nr. %2. In WDSF-Turnieren sind nur Nummern von %3 bis %4 zulässig.\n\n"
                                         "Auf die freie Nr. %5 umstellen?"))
                       .arg(s ? paarName(*s) : QString())
                       .arg(m ? m->startnummer : 0)
                       .arg(kWdsfStartnummerVon)
                       .arg(kWdsfStartnummerBis)
                       .arg(neu);
    QStringList auch, begonnen;
    for (int i = 0; i < static_cast<int>(v.turniere.size()); ++i) {
        const Turnier &x = v.turniere[static_cast<size_t>(i)];
        if (&x == &t || !gleicherNummernkreis(v, x, t) || !meldungVon(x, starterId))
            continue;
        (x.runden.empty() ? auch : begonnen) << anzeigeTitel(x, i);
    }
    if (!auch.isEmpty() || !begonnen.isEmpty())
        text += QStringLiteral("\n\n")
                + trd(QT_TRANSLATE_NOOP("tz::StartnummernvergabeDialog",
                                        "Die neue Nummer gilt auch in: %1. Eine schon ausgegebene Startnummer bitte austauschen."))
                      .arg((auch + begonnen).join(QStringLiteral("; ")));
    if (!begonnen.isEmpty())
        text += QLatin1Char(' ')
                + trd(QT_TRANSLATE_NOOP("tz::StartnummernvergabeDialog",
                                        "Schon begonnen: %1. Wertungen bleiben beim Starter; Wertungsrichter und Leitung bitte informieren."))
                      .arg(begonnen.join(QStringLiteral("; ")));
    return text;
}

std::vector<int> wdsfUmnummern(const Kontext &k, const Turnier &t, const std::vector<int> &starterIds)
{
    const Veranstaltung &v = *k.v;
    if (v.startnummernModus != StartnummernModus::JeTurnier && k.starterGesperrt && !k.starterGesperrt().isEmpty())
        return {};
    std::vector<int> l;
    for (int id : starterIds) {
        // Bearbeitet ein anderer Rechner eines der Turniere, bleibt es beim Hinweis in der Startliste.
        const bool gesperrt = std::any_of(v.turniere.begin(), v.turniere.end(), [&](const Turnier &x) {
            return gleicherNummernkreis(v, x, t) && meldungVon(x, id) && k.turnierBearbeitetVon && !k.turnierBearbeitetVon(x.id).isEmpty();
        });
        if (!gesperrt && wdsfNummerUnzulaessig(v, t, id))
            l.push_back(id);
    }
    return l;
}

int stelleWdsfNummernUm(Veranstaltung &v, Turnier &t, const std::vector<int> &starterIds, QStringList *zeilen)
{
    int n = 0;
    for (int id : starterIds) {
        const Meldung *m = meldungVon(t, id);
        const int alt = m ? m->startnummer : 0;
        const int neu = freieWdsfNummer(v, t, id);
        if (neu == 0 || !setzeStartnummer(v, t, id, neu))
            continue;
        ++n;
        if (const Starter *s = findeStarter(v, id); s && zeilen)
            *zeilen << QStringLiteral("%1 → %2   %3").arg(alt).arg(neu).arg(paarName(*s));
    }
    return n;
}

bool bieteWdsfNummernAn(QWidget *eltern, const Kontext &k, Turnier &t, const std::vector<int> &starterIds)
{
    Veranstaltung &v = *k.v;
    const std::vector<int> ids = wdsfUmnummern(k, t, starterIds);
    if (ids.empty())
        return false;
    const QString titel = trd(QT_TRANSLATE_NOOP("tz::StartnummernvergabeDialog", "Startnummer für WDSF-Turnier"));
    if (ids.size() == 1) {
        const int neu = freieWdsfNummer(v, t, ids.front());
        return neu > 0 && Systemmeldung::question(eltern, titel, wdsfUmnummernText(v, t, ids.front(), neu)) == QMessageBox::Yes
               && setzeStartnummer(v, t, ids.front(), neu);
    }
    // Mehrere auf einmal: eine Frage mit der ganzen Liste.
    Veranstaltung probe = v;
    QStringList zeilen;
    const int n = stelleWdsfNummernUm(probe, probe.turniere[static_cast<size_t>(&t - v.turniere.data())], ids, &zeilen);
    if (n == 0)
        return false;
    constexpr int kZeilen = 15;
    if (zeilen.size() > kZeilen) {
        const auto rest = zeilen.size() - kZeilen;
        zeilen = zeilen.mid(0, kZeilen);
        zeilen << trd(QT_TRANSLATE_NOOP("tz::StartnummernvergabeDialog", "… und %1 weitere")).arg(rest);
    }
    QString text = trd(QT_TRANSLATE_NOOP("tz::StartnummernvergabeDialog",
                                         "%1 Starter haben Nummern, die in WDSF-Turnieren nicht zulässig sind (nur %2 bis %3). Alle auf "
                                         "freie Nummern umstellen?"))
                       .arg(n)
                       .arg(kWdsfStartnummerVon)
                       .arg(kWdsfStartnummerBis)
                   + QStringLiteral("\n\n") + zeilen.join(QLatin1Char('\n'));
    if (v.startnummernModus != StartnummernModus::JeTurnier)
        text += QStringLiteral("\n\n")
                + trd(QT_TRANSLATE_NOOP("tz::StartnummernvergabeDialog",
                                        "Die neuen Nummern gelten auch in den übrigen Turnieren dieser Starter. Schon ausgegebene "
                                        "Startnummern bitte austauschen."));
    return Systemmeldung::bestaetige(eltern, titel, text, trd(QT_TRANSLATE_NOOP("tz::StartnummernvergabeDialog", "Alle umstellen")))
           && stelleWdsfNummernUm(v, t, ids) > 0;
}

} // namespace tz
