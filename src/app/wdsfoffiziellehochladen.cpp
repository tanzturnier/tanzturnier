#include "wdsfoffiziellehochladen.h"
#include "wdsfdialog.h" // richteWdsfEin()

#include "exportdialoge.h" // Programmlizenz
#include "seiten.h"        // anzeigeTitel()
#include "systemfarben.h"

#include "wdsf/wdsfimport.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QLabel>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QVBoxLayout>

namespace tz {

WdsfOffizielleHochladenDialog::WdsfOffizielleHochladenDialog(const QString &token, const Veranstaltung &v, int turnierId, QWidget *eltern)
    : QDialog(eltern), m_v(v), m_turnierId(turnierId), m_melder(m_client)
{
    setWindowTitle(tr("Offizielle zur WDSF hochladen"));
    richteWdsfEin(m_client, token);
    const Turnier *t = turnier();
    m_wettbewerb = t ? wdsfWettbewerbsnummer(*t) : 0;

    auto *layout = new QVBoxLayout(this);
    auto *kopf = new QLabel(tr("%1: Das Programm meldet der WDSF Wertungsgericht, Chairperson, Protokoll und Musik dieses Turniers, soweit sie dort noch "
                               "fehlen. Wer dort schon steht, bleibt unverändert; niemand wird entfernt.")
                                .arg(t ? anzeigeTitel(*t, static_cast<int>(t - m_v.turniere.data())) : QString()),
                            this);
    kopf->setWordWrap(true);
    layout->addWidget(kopf);
    m_ziel = new QLabel(this);
    m_ziel->setWordWrap(true);
    m_ziel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    QFont fett = m_ziel->font();
    fett.setBold(true);
    m_ziel->setFont(fett);
    layout->addWidget(m_ziel);

    m_vorschau = new QPlainTextEdit(this);
    m_vorschau->setReadOnly(true);
    m_vorschau->setMinimumSize(620, 300);
    m_vorschau->setAccessibleName(tr("Vorschau"));
    layout->addWidget(m_vorschau, 1);

    m_bestaetigung = new QCheckBox(tr("Ich habe die Vorschau geprüft; diese Personen sollen zur WDSF."), this);
    layout->addWidget(m_bestaetigung);
    m_balken = new QProgressBar(this);
    m_balken->hide();
    layout->addWidget(m_balken);
    m_meldung = new QLabel(this);
    m_meldung->setWordWrap(true);
    m_meldung->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(m_meldung);

    auto *knoepfe = new QDialogButtonBox(this);
    m_schliessen = knoepfe->addButton(tr("Schließen"), QDialogButtonBox::RejectRole);
    m_abrufen = knoepfe->addButton(tr("Erneut abrufen"), QDialogButtonBox::ActionRole);
    m_senden = knoepfe->addButton(tr("Zur WDSF senden"), QDialogButtonBox::ActionRole);
    m_abrufen->setAutoDefault(false);
    m_senden->setAutoDefault(false); // die Eingabetaste sendet nichts
    m_schliessen->setDefault(true);
    layout->addWidget(knoepfe);

    connect(m_bestaetigung, &QCheckBox::toggled, this, &WdsfOffizielleHochladenDialog::aktualisiere);
    connect(m_senden, &QPushButton::clicked, this, &WdsfOffizielleHochladenDialog::sende);
    connect(m_abrufen, &QPushButton::clicked, this, [this] {
        m_bericht.clear();
        rufeAb();
    });
    connect(knoepfe, &QDialogButtonBox::rejected, this, &WdsfOffizielleHochladenDialog::reject);
    connect(&m_melder, &WdsfOffiziellenmelder::fortschritt, this, [this](int erledigt, int gesamt) {
        m_balken->setRange(0, gesamt);
        m_balken->setValue(erledigt);
    });
    connect(&m_melder, &WdsfOffiziellenmelder::fertig, this, &WdsfOffizielleHochladenDialog::fertig);
    aktualisiere();
    QMetaObject::invokeMethod(this, &WdsfOffizielleHochladenDialog::rufeAb, Qt::QueuedConnection);
}

const Turnier *WdsfOffizielleHochladenDialog::turnier() const
{
    for (const Turnier &t : m_v.turniere)
        if (t.id == m_turnierId)
            return &t;
    return nullptr;
}

std::vector<WdsfOffizielleneintrag> WdsfOffizielleHochladenDialog::kennungen() const
{
    if (m_gesendet.empty())
        return {};
    std::vector<WdsfOffizielleneintrag> l = m_gesendet;
    for (const WdsfOffizielleneintrag &e : m_plan.kennungen)
        if (std::ranges::find(l, e.id, &WdsfOffizielleneintrag::id) == l.end())
            l.push_back(e);
    return l;
}

void WdsfOffizielleHochladenDialog::zeige(const QString &text, bool fehler)
{
    m_meldung->setText(text);
    setzeTextrolle(m_meldung, fehler ? Farbrolle::Fehler : Farbrolle::Keine);
}

void WdsfOffizielleHochladenDialog::aktualisiere()
{
    const bool frei = !m_laedt && !laeuft();
    const bool moeglich = frei && m_geladen && m_plan.moeglich();
    m_bestaetigung->setEnabled(moeglich);
    m_senden->setEnabled(moeglich && m_bestaetigung->isChecked());
    m_abrufen->setEnabled(frei && m_wettbewerb > 0);
}

void WdsfOffizielleHochladenDialog::rufeAb()
{
    if (m_laedt || laeuft())
        return;
    m_ziel->setText(tr("Ziel: %1, Wettbewerb %2").arg(m_client.basis().toString()).arg(m_wettbewerb));
    m_bestaetigung->setChecked(false);
    const Turnier *t = turnier();
    if (!t || m_wettbewerb <= 0) { // der Plan nennt den Grund
        m_plan = t ? planeWdsfOffizielle(m_v, *t, {}, {}, QDate::currentDate()) : WdsfOffiziellenplan();
        zeigePlan();
        return aktualisiere();
    }
    m_laedt = true;
    m_geladen = false;
    if (m_bericht.isEmpty())
        zeige(tr("Rufe ab, wen die WDSF schon führt …"));
    m_balken->setRange(0, 0);
    m_balken->show();
    aktualisiere();
    const int lauf = ++m_lauf;
    // Erst der Wettbewerb selbst: Name und Status; eine falsche Nummer fällt sofort auf.
    m_client.wettbewerb(m_wettbewerb, [this, lauf](const WdsfErgebnis<WdsfWettbewerb> &w) {
        if (lauf != m_lauf)
            return;
        if (!w.ok())
            return gescheitert(w.fehler);
        m_client.offizielleGanz(m_wettbewerb, [this, lauf, w = w.wert](const WdsfErgebnis<QList<WdsfOffizieller>> &e) {
            if (lauf != m_lauf)
                return;
            if (!e.ok())
                return gescheitert(e.fehler);
            m_laedt = false;
            m_balken->hide();
            const Turnier *t = turnier();
            if (!t)
                return aktualisiere();
            m_ziel->setText(tr("Ziel: %1, Wettbewerb %2").arg(m_client.basis().toString()).arg(m_wettbewerb) + QStringLiteral(", ") + w.name);
            m_plan = planeWdsfOffizielle(m_v, *t, w, e.wert, QDate::currentDate());
            m_geladen = true;
            zeigePlan();
            if (m_bericht.isEmpty())
                zeige(tr("Bei der WDSF stehen %1 Offizielle, zu melden sind %2.").arg(e.wert.size()).arg(m_plan.schritte.size()));
            aktualisiere();
        });
    });
}

void WdsfOffizielleHochladenDialog::gescheitert(const WdsfFehler &f)
{
    m_laedt = false;
    m_balken->hide();
    m_plan = {};
    m_vorschau->clear();
    zeige((m_bericht.isEmpty() ? QString() : m_bericht + QLatin1Char('\n'))
              + tr("Der Stand der WDSF ließ sich nicht abrufen, deshalb ist das Senden gesperrt: %1").arg(f.text),
          true);
    aktualisiere();
}

void WdsfOffizielleHochladenDialog::zeigePlan()
{
    QStringList text;
    const auto abschnitt = [&](const QString &titel, const QStringList &zeilen) {
        if (zeilen.isEmpty())
            return;
        if (!text.isEmpty())
            text << QString();
        text << titel;
        for (const QString &z : zeilen)
            text << QStringLiteral("  ") + z;
    };
    QStringList schritte;
    for (const auto &s : m_plan.schritte)
        schritte << s.zeile;
    abschnitt(tr("Das Hochladen ist nicht möglich:"), m_plan.hindernisse);
    abschnitt(tr("Wird nicht gesendet:"), m_plan.nichtGesendet);
    abschnitt(tr("Bitte beachten:"), m_plan.hinweise);
    abschnitt(tr("Das wird gesendet:"), schritte);
    abschnitt(tr("Steht schon bei der WDSF:"), m_plan.vorhanden);
    if (text.isEmpty())
        text << tr("Es gibt nichts zu senden.");
    m_vorschau->setPlainText(text.join(QLatin1Char('\n')));
}

void WdsfOffizielleHochladenDialog::sende()
{
    const Turnier *t = turnier();
    if (!t || m_laedt || laeuft() || !m_geladen || !m_plan.moeglich() || !m_bestaetigung->isChecked())
        return;
    if (!lizenzZumSenden(this, lizenztag(m_v, *t), Lizenzmodul::Wdsf))
        return zeige(tr("Nicht gesendet: Es fehlt eine Programmlizenz mit dem Modul WDSF für den Turniertag."), true);
    m_schliessen->setText(tr("Anhalten"));
    m_balken->show();
    zeige(tr("Sende …"));
    m_client.setzeSchreibenErlaubt(true);
    m_melder.starte(m_plan);
    aktualisiere();
}

void WdsfOffizielleHochladenDialog::fertig(const WdsfOffiziellenergebnis &e)
{
    m_client.setzeSchreibenErlaubt(false);
    m_ergebnis = e;
    m_gesendet.insert(m_gesendet.end(), e.kennungen.begin(), e.kennungen.end());
    m_schliessen->setText(tr("Schließen"));
    m_schliessen->setEnabled(true);
    QStringList text;
    const int gesamt = static_cast<int>(m_plan.schritte.size());
    text << (e.ganz() ? tr("Fertig: Die WDSF hat alle %1 Offiziellen angenommen.").arg(gesamt)
                      : tr("Nicht vollständig: Die WDSF hat %1 von %2 Offiziellen angenommen.").arg(e.gesendet).arg(gesamt));
    if (!e.abbruch.isEmpty())
        text << e.abbruch;
    text += e.fehler.mid(0, 8);
    if (e.fehler.size() > 8)
        text << tr("… und %1 weitere").arg(e.fehler.size() - 8);
    m_bericht = text.join(QLatin1Char('\n'));
    zeige(m_bericht, !e.ganz());
    rufeAb(); // Melden ist nicht wiederholbar: der nächste Lauf braucht den neuen Stand
}

void WdsfOffizielleHochladenDialog::reject()
{
    if (laeuft()) {
        m_melder.abbrechen();
        m_schliessen->setEnabled(false);
        m_meldung->setText(tr("Hält nach der laufenden Anfrage an …"));
        return;
    }
    ++m_lauf;
    QDialog::reject();
}

} // namespace tz
