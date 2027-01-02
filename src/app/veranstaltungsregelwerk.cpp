#include "veranstaltungsregelwerk.h"

#include "daten/regelwerkdatei.h"
#include "kern/modell.h"
#include "kern/regelfassung.h"
#include "regelstandabgleich.h"
#include "systemmeldung.h"

#include <QCoreApplication>
#include <QMessageBox>

namespace tz {

namespace {

struct Texte { // Übersetzungen stehen weiter unter dem Hauptfenster
    Q_DECLARE_TR_FUNCTIONS(tz::Hauptfenster)
};

} // namespace

Veranstaltungsregelwerk::Veranstaltungsregelwerk(const Fensterzugang &fenster) : m_f(fenster) {}

// Regeldaten (ADR „Regelwerk als Daten“): mitgelieferte Ressourcen und
// eigene Fassungen aus dem Benutzerordner anmelden; es gilt die Fassung der
// Veranstaltung. Abgelehnte Dateien werden gemeldet, nie ersetzt.
void Veranstaltungsregelwerk::meldeAn()
{
    QStringList meldungen;
    meldeMitgelieferteRegelwerkeAn(&meldungen, QStringLiteral(":/regelwerk"), &m_warnungen);
    meldeEigeneRegelwerkeAn(&meldungen, &m_warnungen);
    for (const QString &m : meldungen)
        qWarning("Regelwerk: %s", qPrintable(m));
    // Unbekannte Zusatzfelder: sichtbar (Protokoll, Statuszeile, Veranstaltungsdaten), nicht still.
    for (const QString &w : m_warnungen)
        qWarning("Regelwerk: Warnung %s", qPrintable(w));
    if (!m_warnungen.isEmpty())
        m_f.melde(Texte::tr("Regeldateien mit Hinweisen beim Laden (%1), siehe Stammdaten → "
                                    "Veranstaltung → Regelwerke verwalten.")
                                     .arg(m_warnungen.size()),
                                 20000);
}

void Veranstaltungsregelwerk::waehle()
{
    // Kontext zeigt auf m_regelwerk, bleibt gültig. Fehlt die Fassung, bleibt
    // es leer (regelwerkGeladen() == false) – kein Rückfall auf eine andere.
    m_regelwerk = regelnDerVeranstaltung(m_f.v, Verband::DTV);
}

bool Veranstaltungsregelwerk::pruefeStand(Veranstaltung &v)
{
    m_hinweis.clear();
    const QString titel = Texte::tr("Regelwerksstand");
    Regelstandabgleich abgleich({
        .frage = [&](const QString &text) {
            return m_frage ? m_frage(titel, text) : Systemmeldung::question(m_f.fenster, titel, text) == QMessageBox::Yes;
        },
        .melde = [&](const QString &text, bool warnung) {
            if (m_meldung)
                m_meldung(titel, text);
            else if (warnung)
                Systemmeldung::warning(m_f.fenster, titel, text);
            else
                Systemmeldung::information(m_f.fenster, titel, text);
        },
    });
    const bool geaendert = abgleich.pruefe(v);
    m_hinweis = abgleich.hinweise().join(QStringLiteral("\n\n"));
    if (!m_hinweis.isEmpty())
        m_f.melde(abgleich.hinweise().constLast().section(u'\n', 0, 0), 15000);
    return geaendert;
}

} // namespace tz
