#include "ajsausfallfrage.h"

#include "anzeigenamen.h"
#include "starterbezeichnung.h"
#include "systemmeldung.h"

#include "kern/ajs.h"
#include "kern/stammdaten.h"

#include <algorithm>

#include <QCoreApplication>
#include <QInputDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QWidget>

namespace tz {

namespace {

QString qs(const std::string &s) { return QString::fromStdString(s); }

class Ausfallfragen {
    Q_DECLARE_TR_FUNCTIONS(tz::AjsRundenDialog)
public:
    Ausfallfragen(QWidget *eltern, const Veranstaltung &v, const Turnier &t, const Runde &r) : m_eltern(eltern), m_v(v), m_t(t), m_r(r) {}
    std::optional<AjsAusfallwunsch> frage();

private:
    int fragePaar();
    int frageVorfall();
    int frageTanz();
    std::string frageBegruendung(bool disqualifikationBleibt);
    bool ersetzeVermerk(const Rundenausfall &bisher);

    QWidget *m_eltern;
    const Veranstaltung &m_v;
    const Turnier &m_t;
    const Runde &m_r;
};

std::optional<AjsAusfallwunsch> Ausfallfragen::frage()
{
    enum { Aufgabe, AufgabeAbTanz, Disqualifikation, Zuruecknehmen };
    if (!istAjsRunde(m_r) || m_r.startnummern.empty())
        return std::nullopt;
    const int nr = fragePaar();
    const int was = nr > 0 ? frageVorfall() : -1;
    if (was < 0)
        return std::nullopt;
    const auto &ausfaelle = m_r.ausfaelle;
    const auto da = std::find_if(ausfaelle.begin(), ausfaelle.end(), [nr](const Rundenausfall &x) { return x.startnummer == nr; });
    const bool warDq = da != ausfaelle.end() && da->art == Ausfallart::Disqualifikation;
    if (was == Zuruecknehmen) {
        const std::string grund = warDq ? frageBegruendung(true) : std::string();
        if (warDq && grund.empty())
            return std::nullopt;
        return AjsAusfallwunsch{nr, true, 0, Ausfallart::Aufgabe, grund};
    }
    if (da != ausfaelle.end() && !ersetzeVermerk(*da)) // eine Disqualifikation verschwindet nie stillschweigend
        return std::nullopt;
    const int ab = was == AufgabeAbTanz ? frageTanz() : 0;
    if (ab < 0)
        return std::nullopt;
    const bool mitGrund = was == Disqualifikation || warDq; // auch wer eine Disqualifikation ersetzt, begründet es
    const std::string grund = mitGrund ? frageBegruendung(warDq) : std::string();
    if (mitGrund && grund.empty())
        return std::nullopt;
    return AjsAusfallwunsch{nr, false, ab, was == Disqualifikation ? Ausfallart::Disqualifikation : Ausfallart::Aufgabe, grund};
}

// Startnummer oder 0
int Ausfallfragen::fragePaar()
{
    QStringList paare{tr("– bitte wählen –")}; // nichts vorgewählt: ein schnelles OK trifft kein falsches Paar
    for (int nr : m_r.startnummern) {
        const Starter *s = starterMitNummer(m_v, m_t, nr);
        paare << QStringLiteral("%1 %2").arg(nr).arg(s ? qs(anzeigename(*s)) : QString());
    }
    bool ok = false;
    const QString p = QInputDialog::getItem(m_eltern, m_eltern->windowTitle(), starterText(m_v, m_t, tr("Paar (Startnummer)")), paare, 0, false, &ok);
    return ok ? p.section(QLatin1Char(' '), 0, 0).toInt() : 0;
}

// Zeile der Auswahl ohne „bitte wählen“, sonst -1
int Ausfallfragen::frageVorfall()
{
    bool ok = false;
    const QStringList arten{tr("– bitte wählen –"), tr("Rückzug vor der Runde (Letzter, niemand rückt nach)"), tr("Rückzug ab einem Tanz"),
                            tr("Disqualifikation (Letzter der Runde)"), tr("Rückzug/Disqualifikation zurücknehmen")};
    const QString a = QInputDialog::getItem(m_eltern, m_eltern->windowTitle(), tr("Was ist geschehen?"), arten, 0, false, &ok);
    return ok ? static_cast<int>(arten.indexOf(a)) - 1 : -1;
}

// Erster Tanz, den das Paar nicht mehr tanzt, sonst -1
int Ausfallfragen::frageTanz()
{
    QStringList tn;
    const auto &taenze = effektiveTaenze(m_t, m_r);
    for (std::size_t k = 1; k < taenze.size(); ++k)
        tn << anzeigeTanz(taenze[k]);
    if (tn.isEmpty())
        return -1;
    bool ok = false;
    const QString t = QInputDialog::getItem(m_eltern, m_eltern->windowTitle(), tr("Nicht mehr getanzt ab"), tn, 0, false, &ok);
    return ok ? static_cast<int>(tn.indexOf(t)) + 1 : -1;
}

// Leer: abgebrochen oder nichts eingegeben
std::string Ausfallfragen::frageBegruendung(bool disqualifikationBleibt)
{
    bool ok = false;
    const QString grund = QInputDialog::getText(m_eltern, m_eltern->windowTitle(), tr("Begründung (Pflicht)"), QLineEdit::Normal, {}, &ok).trimmed();
    if (ok && !grund.isEmpty())
        return grund.toStdString();
    if (disqualifikationBleibt)
        Systemmeldung::information(m_eltern, m_eltern->windowTitle(), tr("Ohne Begründung bleibt die Disqualifikation bestehen."));
    return {};
}

bool Ausfallfragen::ersetzeVermerk(const Rundenausfall &x)
{
    const QString art = x.art == Ausfallart::Disqualifikation ? tr("Disqualifikation") : tr("Rückzug");
    const QString grund = x.begruendung.empty() ? QString() : QStringLiteral(" (%1)").arg(qs(x.begruendung));
    return Systemmeldung::bestaetige(m_eltern, m_eltern->windowTitle(),
                                     tr("Für Nr. %1 ist schon vermerkt: %2. Ersetzen? Das wird im Turnierbericht vermerkt.")
                                         .arg(x.startnummer).arg(art + grund),
                                     tr("Ersetzen"), QMessageBox::Warning);
}

} // namespace

std::optional<AjsAusfallwunsch> frageAjsAusfall(QWidget *eltern, const Veranstaltung &v, const Turnier &t, const Runde &r)
{
    return Ausfallfragen(eltern, v, t, r).frage();
}

} // namespace tz
