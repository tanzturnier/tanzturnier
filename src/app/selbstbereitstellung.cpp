#include "selbstbereitstellung.h"

#include "netzanzeige.h"

#include <QTimer>

#include <utility>

namespace tz {

SelbstBereitstellung::SelbstBereitstellung(Umgebung u, QObject *eltern) : QObject(eltern), m_u(std::move(u)) {}

void SelbstBereitstellung::setzeAn(bool an)
{
    m_an = an;
    m_nichtVonSelbst.clear();
    pruefe();
}

void SelbstBereitstellung::setzeRuhetext(const QString &text)
{
    if (text == m_ruheText)
        return;
    m_ruheText = text;
    m_u.anzeigen();
}

// Gespeicherte Datei aus der Zeit vor der Kennung: einmal speichern (vergibt die Kennung), dann bereitstellen.
QString SelbstBereitstellung::gesicherteKennung()
{
    const QString kennung = QString::fromStdString(m_u.veranstaltung().kennung);
    if (m_u.pfad().isEmpty() || !kennung.isEmpty() || m_kennungGesichert == m_u.pfad())
        return kennung;
    m_kennungGesichert = m_u.pfad();
    return m_u.speichere() ? QString::fromStdString(m_u.veranstaltung().kennung) : kennung;
}

void SelbstBereitstellung::pruefe()
{
    // Während der Suche nicht selbst bereitstellen (sonst „nimmt schon teil“).
    if (!m_an || m_fragtGerade || m_u.nurAnsicht() || m_u.sucht())
        return;
    Netzbetrieb *b = m_u.vorhanden();
    const Netzbetrieb::Modus modus = b ? b->modus() : Netzbetrieb::Modus::Aus;
    if (modus == Netzbetrieb::Modus::Arbeitsplatz)
        return;
    const bool hauptrechner = modus == Netzbetrieb::Modus::Hauptrechner;
    Netzschrittlage lage;
    lage.auswahl = m_u.zeigtAuswahl();
    lage.vonSelbst = !b || b->einstellungen().vonSelbstBereitstellen;
    if (!lage.auswahl && lage.vonSelbst) {
        lage.kennung = gesicherteKennung();
        if (lage.kennung != m_nichtVonSelbst)
            m_nichtVonSelbst.clear(); // andere Veranstaltung offen
    }
    lage.gespeichert = !m_u.pfad().isEmpty();
    lage.nichtVonSelbst = m_nichtVonSelbst;
    switch (netzschritt(lage)) {
    case Netzschritt::Geschlossen:
        // Veranstaltung geschlossen: Bereitstellung endet; beim nächsten Öffnen wieder von selbst.
        if (hauptrechner)
            b->beenden();
        m_nichtVonSelbst.clear();
        return setzeRuhetext({});
    case Netzschritt::Abgeschaltet:
        return setzeRuhetext({});
    case Netzschritt::ErstSpeichern:
        if (hauptrechner)
            b->beenden();
        return setzeRuhetext(tr("nicht im Netz – erst speichern"));
    case Netzschritt::NichtVonSelbst:
        return setzeRuhetext(hauptrechner ? QString() : ruhetextNichtVonSelbst(lage.kennung));
    case Netzschritt::Bereitstellen:
        return stelleVonSelbstBereit(lage.kennung);
    }
}

QString SelbstBereitstellung::ruhetextNichtVonSelbst(const QString &kennung) const
{
    const Netzbetrieb *b = m_u.vorhanden();
    return b && !b->laeuftSchonBei().hauptrechnerName.isEmpty() && b->laeuftSchonBei().kennung == kennung
               ? tr("nicht im Netz – läuft auf „%1“").arg(b->laeuftSchonBei().hauptrechnerName)
               : tr("nicht im Netz bereitgestellt");
}

void SelbstBereitstellung::stelleVonSelbstBereit(const QString &kennung)
{
    QString ruhe;
    Netzbetrieb *b = m_u.betrieb();
    switch (b->automatischBereitstellen([v = m_u.veranstaltung] { return &v(); })) {
    case Netzbetrieb::Automatik::Bereitgestellt:
    case Netzbetrieb::Automatik::Abgeschaltet:
        break;
    case Netzbetrieb::Automatik::Wartet:
        ruhe = tr("Netz: suche andere Rechner …");
        break;
    case Netzbetrieb::Automatik::NichtGespeichert:
        ruhe = tr("nicht im Netz – erst speichern");
        break;
    case Netzbetrieb::Automatik::LaeuftSchon: {
        m_nichtVonSelbst = kennung;
        const Netzziel z = b->laeuftSchonBei();
        ruhe = tr("nicht im Netz – läuft auf „%1“").arg(z.hauptrechnerName);
        setzeRuhetext(ruhe);
        if (z.adresse.isEmpty())
            return;
        frageStattdessenVerbinden(z);
        return;
    }
    case Netzbetrieb::Automatik::Fehler:
        m_nichtVonSelbst = kennung;
        ruhe = tr("nicht im Netz – Netzdienst nicht gestartet");
        m_u.melde(tr("Netzwerk"),
                  tr("Die Veranstaltung ließ sich nicht im Netz bereitstellen (Port %1/TCP belegt? Läuft das Programm "
                     "zweimal?). Einzelplatzbetrieb geht weiter; Details im Netzprotokoll.")
                      .arg(b->einstellungen().dienstPort));
        break;
    }
    setzeRuhetext(ruhe);
}

void SelbstBereitstellung::frageStattdessenVerbinden(const Netzziel &z)
{
    // Zwei Hauptrechner durch bloßes Öffnen einer Kopie verhindern.
    QTimer::singleShot(0, this, [this, z] {
        m_fragtGerade = true;
        const bool ja = m_u.frage(tr("Veranstaltung läuft schon"),
                                  tr("„%1“ läuft schon auf dem Rechner „%2“ (%3).\n\nDieser Rechner stellt sie deshalb "
                                     "nicht selbst bereit. Als Arbeitsplatz verbinden (nur Ansicht)?")
                                      .arg(z.name, z.hauptrechnerName, z.adresse));
        m_fragtGerade = false;
        if (ja)
            m_u.verbinde(z);
    });
}

} // namespace tz
