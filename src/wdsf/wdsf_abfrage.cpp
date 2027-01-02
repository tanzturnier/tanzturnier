// Lesende Abfragen an die WDSF-API von der Kommandozeile, zum Prüfen von
// Token und Antworten ohne die Oberfläche. Das Token kommt aus der
// Umgebungsvariable WDSF_API_KEY und nie über die Kommandozeile (sie stünde
// in der Prozessliste und im Verlauf der Shell).
//
//   WDSF_API_KEY=… wdsf_abfrage [--basis URL] <abfrage> [angaben]
//
//   pruefen                         Token prüfen
//   laender | altersgruppen
//   wettbewerbe <von> <bis>         Datum als JJJJ-MM-TT
//   wettbewerb <nummer>
//   veranstaltungen <von> <bis> [ort]   Ort genau wie bei der WDSF
//   veranstaltung <gruppe>          alle Wettbewerbe einer Veranstaltung
//   uebernahme <gruppe> [ergebnisse [wettbewerb]]   was „Aus WDSF-Datenbank …“ daraus anlegen würde
//   startliste <wettbewerb>
//   teilnehmer <nummer>
//   offizielle <wettbewerb>
//   person <MIN> | personen <name>
//   paar <kennung> | paare <name>
//   rangliste <altersgruppe> <disziplin> <division> [anzahl]
//   export-personen | export-paare  nur die Anzahl
#include "wdsfclient.h"
#include "wdsfbestand.h"
#include "wdsfimport.h"

#include "daten/regelwerkdatei.h"
#include "kern/ajs.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QTextStream>

using namespace tz;

namespace {

// Eine Abfrage; die Methoden heißen wie in der Übersicht oben und enden, wenn die Antwort da ist, mit fertig().
class Abfrage {
public:
    explicit Abfrage(const QStringList &angaben) : arg(angaben) {}
    bool beginne(); // false = Aufruf falsch

private:
    void pruefen();
    void laender();
    void altersgruppen();
    void wettbewerbe();
    void bestand();
    void lizenzen();
    void veranstaltungen();
    void veranstaltung();
    void uebernahme();
    void wettbewerb();
    void startliste();
    void teilnehmer();
    void offizielle();
    void person();
    void personen();
    void paar();
    void paare();
    void rangliste();
    void exportPersonen();
    void exportPaare();

    void uebernahmeWettbewerb();
    void zeigeUebernahme(const WdsfVeranstaltungsdaten &daten);
    void zeigeRunden(const Veranstaltung &v);
    void ladeRegeln();
    void pruefeLizenzen();
    void zeigeLizenzen(const WdsfBestand &b);

    bool nimmBasis();
    QString a(int i) const { return arg.value(i); }
    bool gut(const WdsfFehler &f);
    void fertig();
    WdsfVeranstaltungslader *neuerLader();

    QStringList arg;
    QTextStream aus{stdout}, err{stderr};
    WdsfClient c;
    int ende = 0;
    Veranstaltung m_geprueft; // „lizenzen“
};

bool Abfrage::nimmBasis()
{
    if (arg.size() < 2 || arg.at(0) != QLatin1String("--basis"))
        return true;
    QString grund;
    if (const QUrl u = wdsfBasis(arg.at(1), &grund); !u.isValid() || !c.setzeBasis(u)) {
        err << grund << "\n";
        return false;
    }
    arg = arg.mid(2);
    return true;
}

bool Abfrage::beginne()
{
    if (!nimmBasis())
        return false;
    if (arg.isEmpty()) {
        err << "Aufruf: WDSF_API_KEY=… wdsf_abfrage [--basis URL] <abfrage> [angaben], siehe Kopf von wdsf_abfrage.cpp\n";
        return false;
    }
    c.setzeToken(qEnvironmentVariable("WDSF_API_KEY"));
    static const QHash<QString, void (Abfrage::*)()> abfragen{
        {QStringLiteral("pruefen"), &Abfrage::pruefen},
        {QStringLiteral("laender"), &Abfrage::laender},
        {QStringLiteral("altersgruppen"), &Abfrage::altersgruppen},
        {QStringLiteral("wettbewerbe"), &Abfrage::wettbewerbe},
        {QStringLiteral("bestand"), &Abfrage::bestand},
        {QStringLiteral("lizenzen"), &Abfrage::lizenzen},
        {QStringLiteral("veranstaltungen"), &Abfrage::veranstaltungen},
        {QStringLiteral("veranstaltung"), &Abfrage::veranstaltung},
        {QStringLiteral("uebernahme"), &Abfrage::uebernahme},
        {QStringLiteral("wettbewerb"), &Abfrage::wettbewerb},
        {QStringLiteral("startliste"), &Abfrage::startliste},
        {QStringLiteral("teilnehmer"), &Abfrage::teilnehmer},
        {QStringLiteral("offizielle"), &Abfrage::offizielle},
        {QStringLiteral("person"), &Abfrage::person},
        {QStringLiteral("personen"), &Abfrage::personen},
        {QStringLiteral("paar"), &Abfrage::paar},
        {QStringLiteral("paare"), &Abfrage::paare},
        {QStringLiteral("rangliste"), &Abfrage::rangliste},
        {QStringLiteral("export-personen"), &Abfrage::exportPersonen},
        {QStringLiteral("export-paare"), &Abfrage::exportPaare},
    };
    const auto f = abfragen.value(arg.at(0));
    if (!f) {
        err << "Unbekannte Abfrage: " << arg.at(0) << "\n";
        return false;
    }
    (this->*f)();
    return true;
}

// Gibt den Fehler aus und beendet; true, wenn es weitergeht.
bool Abfrage::gut(const WdsfFehler &f)
{
    if (f) {
        err << f.text << " [HTTP " << f.http << ", Meldung " << f.nummer << "]\n";
        ende = 1;
    }
    return !f;
}

void Abfrage::fertig()
{
    aus.flush();
    err.flush();
    QCoreApplication::exit(ende);
}

WdsfVeranstaltungslader *Abfrage::neuerLader()
{
    auto *lader = new WdsfVeranstaltungslader(c, &c);
    QObject::connect(lader, &WdsfVeranstaltungslader::fehlgeschlagen, [this](const QString &text) {
        aus << "Fehler: " << text << "\n";
        fertig();
    });
    return lader;
}

void Abfrage::pruefen()
{
    c.pruefeVerbindung([this](bool ok, const QString &text) {
        (ok ? aus : err) << text << "\n";
        ende = ok ? 0 : 1;
        fertig();
    });
}

void Abfrage::laender()
{
    c.laender([this](const auto &e) {
        if (gut(e.fehler))
            for (const WdsfLand &l : e.wert)
                aus << l.name << "  " << l.iso2 << (l.mitgliedsverband ? "" : "  (kein Mitgliedsverband)") << "\n";
        fertig();
    });
}

void Abfrage::altersgruppen()
{
    c.altersgruppen([this](const auto &e) {
        if (gut(e.fehler))
            for (const WdsfAltersgruppe &g : e.wert)
                aus << g.name << "  " << g.vonAlter << "-" << g.bisAlter << "  " << g.divisionen.join(", ") << "\n";
        fertig();
    });
}

void Abfrage::wettbewerbe()
{
    WdsfWettbewerbFilter f;
    f.von = QDate::fromString(a(1), Qt::ISODate);
    f.bis = QDate::fromString(a(2), Qt::ISODate);
    c.wettbewerbe(f, [this](const auto &e) {
        if (gut(e.fehler)) {
            for (const WdsfWettbewerb &w : e.wert)
                aus << w.id << "  " << w.datum.toString(Qt::ISODate) << "  " << w.status << "  " << w.name << "\n";
            aus << e.wert.size() << " Wettbewerbe\n";
        }
        fertig();
    });
}

void Abfrage::bestand()
{
    // bestand <datei>: ganzen Bestand herunterladen und ablegen
    auto *lader = new WdsfBestandLader(&c, &c);
    QObject::connect(lader, &WdsfBestandLader::fortschritt, [this](const QString &t) { aus << t << "\n"; aus.flush(); });
    QObject::connect(lader, &WdsfBestandLader::fertig, [this, lader](bool ok, const QString &fehler) {
        QString grund;
        if (!ok)
            aus << "Fehler: " << fehler << "\n";
        else if (!speichereWdsfBestand(lader->bestand(), a(1), &grund))
            aus << grund << "\n";
        else
            aus << lader->bestand().personen.size() << " Personen, " << lader->bestand().paare.size() << " Paare, gültig bis "
                << lader->bestand().gueltigBis().toString(Qt::ISODate) << ", Datei " << QFileInfo(a(1)).size() / 1024 << " KB\n";
        fertig();
    });
    lader->lade();
}

void Abfrage::lizenzen()
{
    // lizenzen <gruppe> <datei>|online: Starter und Offizielle der Veranstaltung prüfen
    WdsfVeranstaltungslader *lader = neuerLader();
    WdsfGruppe g;
    g.id = a(1).toInt();
    QObject::connect(lader, &WdsfVeranstaltungslader::wettbewerbeGeladen, [lader, g](const QList<WdsfWettbewerb> &l) { lader->ladeDaten(g, l, {}); });
    QObject::connect(lader, &WdsfVeranstaltungslader::datenGeladen, [this](const WdsfVeranstaltungsdaten &daten) {
        m_geprueft = veranstaltungAusWdsf(daten, QStringLiteral("Probe"));
        pruefeLizenzen();
    });
    lader->ladeWettbewerbe(g);
}

void Abfrage::pruefeLizenzen()
{
    if (a(2) == QLatin1String("online")) {
        auto *abruf = new WdsfLizenzabruf(&c, &c);
        QObject::connect(abruf, &WdsfLizenzabruf::fertig, [this, abruf](bool ok, const QString &fehler) {
            if (!ok)
                aus << "Fehler: " << fehler << "\n";
            aus << abruf->bestand().personen.size() << " Personen, " << abruf->bestand().paare.size() << " Paare abgefragt\n";
            zeigeLizenzen(abruf->bestand());
        });
        abruf->lade(m_geprueft, {});
    } else {
        WdsfBestand b;
        QString grund;
        if (!ladeWdsfBestand(b, a(2), &grund))
            aus << "Bestand nicht lesbar: " << grund << "\n";
        zeigeLizenzen(b);
    }
}

void Abfrage::zeigeLizenzen(const WdsfBestand &b)
{
    const WdsfLizenzpruefung p = pruefeWdsfLizenzen(m_geprueft, {}, b);
    for (const WdsfLizenzbefund &f : p.befunde)
        if (f.stufe != WdsfBefundstufe::InOrdnung)
            aus << (f.stufe == WdsfBefundstufe::Fehler ? "FEHLER  " : "Hinweis ") << f.turnierId << " " << f.rolle << " "
                << f.startnummer << " " << f.wer << ": " << f.texte.join(QStringLiteral(" | ")) << "\n";
    aus << p.geprueft << " geprüft, " << p.fehler << " Fehler, " << p.hinweise << " Hinweise, " << p.vorschlaege
        << " Vorschläge, " << p.teams << " Teams ungeprüft\n";
    fertig();
}

void Abfrage::veranstaltungen()
{
    c.gruppen(a(3), QDate::fromString(a(1), Qt::ISODate), QDate::fromString(a(2), Qt::ISODate), [this](const auto &e) {
        if (gut(e.fehler))
            for (const WdsfGruppe &g : e.wert)
                aus << g.id << "  " << g.von.toString(Qt::ISODate) << " bis " << g.bis.toString(Qt::ISODate) << "  " << g.ort << " ("
                    << g.land << ")\n";
        fertig();
    });
}

void Abfrage::veranstaltung()
{
    WdsfWettbewerbFilter f;
    f.gruppe = a(1).toInt();
    c.wettbewerbe(f, [this](const auto &e) {
        if (gut(e.fehler))
            for (const WdsfWettbewerb &w : e.wert)
                aus << w.id << "  " << w.datum.toString(Qt::ISODate) << "  " << w.altersgruppe << " " << w.disziplin << " "
                    << w.division << "  " << w.art << "  " << w.status << "\n";
        fertig();
    });
}

void Abfrage::uebernahme()
{
    if (a(1) == QLatin1String("wettbewerb"))
        return uebernahmeWettbewerb();
    WdsfVeranstaltungslader *lader = neuerLader();
    WdsfGruppe g;
    g.id = a(1).toInt();
    QObject::connect(lader, &WdsfVeranstaltungslader::wettbewerbeGeladen, [this, lader, g](const QList<WdsfWettbewerb> &l) {
        WdsfUebernahme alles;
        alles.ergebnisse = a(2) == QLatin1String("ergebnisse");
        QList<WdsfWettbewerb> nur;
        for (const WdsfWettbewerb &w : l)
            if (a(3).isEmpty() || w.id == a(3).toInt())
                nur << w;
        lader->ladeDaten(g, nur, alles);
    });
    QObject::connect(lader, &WdsfVeranstaltungslader::datenGeladen, [this](const WdsfVeranstaltungsdaten &daten) { zeigeUebernahme(daten); });
    lader->ladeWettbewerbe(g);
}

void Abfrage::uebernahmeWettbewerb()
{
    // uebernahme wettbewerb <nummer>: ein einzelner Wettbewerb mit Ergebnissen, ohne Veranstaltung
    c.wettbewerb(a(2).toInt(), [this](const auto &e) {
        if (!gut(e.fehler))
            return fertig();
        WdsfVeranstaltungslader *lader = neuerLader();
        QObject::connect(lader, &WdsfVeranstaltungslader::datenGeladen, [this](const WdsfVeranstaltungsdaten &daten) { zeigeUebernahme(daten); });
        WdsfUebernahme alles;
        alles.ergebnisse = true;
        lader->ladeDaten({}, {e.wert}, alles);
    });
}

// Runden brauchen das Regelwerk; die App bettet es ein, hier kommt es aus der Datei.
void Abfrage::ladeRegeln()
{
    if (QFile f(QStringLiteral(TZ_REGELWERK_ORDNER "/wdsf-2027.json")); f.open(QIODevice::ReadOnly)) {
        Regelwerk r;
        QString fehler;
        if (ladeRegelwerk(f.readAll(), r, &fehler))
            registriereRegelwerk(r);
        else
            err << fehler << "\n";
    }
}

void Abfrage::zeigeUebernahme(const WdsfVeranstaltungsdaten &daten)
{
    WdsfImportbericht b;
    ladeRegeln();
    const Veranstaltung v = veranstaltungAusWdsf(daten, QStringLiteral("Probe"), &b);
    aus << QString::fromStdString(v.datumVon) << " bis " << QString::fromStdString(v.datumBis) << ": " << b.turniere
        << " Turniere, " << b.paare << " Starter, " << b.meldungen << " Meldungen, " << b.wertungsrichter << " Wertungsrichter, "
        << v.funktionaere.size() << " weitere Offizielle\n";
    for (const Turnier &t : v.turniere)
        aus << QString::fromStdString(t.datum) << "  " << QString::fromStdString(t.wdsfNummer) << "  "
            << QString::fromStdString(t.turnierform) << " | " << QString::fromStdString(t.startgruppe) << " | "
            << QString::fromStdString(t.turnierart) << "  " << t.meldungen.size() << " Starter, " << t.wertungsrichterIds.size()
            << " WR, Chairperson " << (t.rollen.chairmanId ? "ja" : "nein") << "\n";
    zeigeRunden(v);
    aus << b.runden << " Runden in " << b.turniereMitErgebnissen << " Turnieren, davon " << b.rundenRoh
        << " abweichend vom Rundenplan; Plätze gleich " << b.plaetzeGleich << " von " << b.plaetzeVerglichen << "\n";
    int ohneMin = 0;
    for (const Starter &st : v.starter)
        ohneMin += st.art == StarterArt::Paar && (st.partner.wdsfId.empty() || st.partnerin.wdsfId.empty());
    aus << "Paare ohne vollständige MIN: " << ohneMin << "\n";
    for (const QString &h : b.hinweise)
        aus << "Hinweis: " << h << "\n";
    fertig();
}

void Abfrage::zeigeRunden(const Veranstaltung &v)
{
    for (const Turnier &t : v.turniere)
        for (std::size_t i = 0; i < t.runden.size(); ++i) {
            const Runde &r = t.runden[i];
            aus << "   " << QString::fromStdString(t.wdsfNummer) << " Runde " << i + 1 << ": "
                << QString::fromStdString(r.bezeichnung) << " " << (istAjsRunde(r) ? "AJS" : istPlatzierungsrunde(r) ? "Plätze" : "Kreuze")
                << ", " << r.startnummern.size() << " Starter, Kreuzvorgabe " << r.zuQualifizieren << ", weiter " << r.schnitt
                << ", WR " << effektiveWertungsrichter(t, r).size() << ", Toleranz " << r.ajs.toleranz << "\n";
        }
}

void Abfrage::wettbewerb()
{
    c.wettbewerb(a(1).toInt(), [this](const auto &e) {
        if (gut(e.fehler)) {
            const WdsfWettbewerb &w = e.wert;
            aus << w.id << "  " << w.name << "\n"
                << w.datum.toString(Qt::ISODate) << "  " << w.ort << " (" << w.land << ")\n"
                << w.altersgruppe << " " << w.disziplin << " " << w.division << ", Status " << w.status << ", Koeffizient "
                << w.koeffizient << "\n";
        }
        fertig();
    });
}

void Abfrage::startliste()
{
    c.teilnehmerliste(a(1).toInt(), [this](const auto &e) {
        if (gut(e.fehler)) {
            for (const WdsfTeilnehmer &t : e.wert)
                aus << t.id << "  Nr. " << t.startnummer << "  " << t.land << "  " << t.status << "  " << t.name << "\n";
            aus << e.wert.size() << " Teilnehmer\n";
        }
        fertig();
    });
}

void Abfrage::teilnehmer()
{
    c.teilnehmer(a(1).toInt(), [this](const auto &e) {
        if (gut(e.fehler)) {
            const WdsfTeilnehmer &t = e.wert;
            aus << t.id << "  Nr. " << t.startnummer << "  " << t.name << " (" << t.land << "), " << t.status << ", Platz " << t.platz
                << ", Paar " << t.paarId << "\n";
            for (const WdsfAthlet &p : t.athleten)
                aus << "  " << p.min << "  " << p.vorname << " " << p.nachname << "\n";
            for (const WdsfRunde &r : t.runden)
                aus << "  Runde " << r.name << ": " << r.taenze.size() << " Tänze\n";
        }
        fertig();
    });
}

void Abfrage::offizielle()
{
    c.offizielleGanz(a(1).toInt(), [this](const auto &e) {
        if (gut(e.fehler))
            for (const WdsfOffizieller &o : e.wert)
                aus << o.id << "  " << o.kennung.leftJustified(3) << o.aufgabe.leftJustified(13) << o.min << "  " << o.name << " ("
                    << o.land << ")\n";
        fertig();
    });
}

void Abfrage::person()
{
    c.person(a(1).toInt(), [this](const auto &e) {
        if (gut(e.fehler)) {
            const WdsfPerson &p = e.wert;
            aus << p.min << "  " << p.name << "  " << p.land << "  " << p.altersgruppe << "\n";
            for (const WdsfLizenz &l : p.lizenzen)
                aus << "  " << l.art << " " << l.division << ": " << l.status << " bis " << l.gueltigBis.toString(Qt::ISODate) << "\n";
        }
        fertig();
    });
}

void Abfrage::personen()
{
    WdsfPersonenFilter f;
    f.name = a(1);
    c.personen(f, [this](const auto &e) {
        if (gut(e.fehler))
            for (const WdsfPerson &p : e.wert)
                aus << p.min << "  " << p.land << "  " << p.name << "  " << p.aktivesPaar << "\n";
        fertig();
    });
}

void Abfrage::paar()
{
    c.paar(a(1), [this](const auto &e) {
        if (gut(e.fehler))
            aus << e.wert.id << "  " << e.wert.name << "  " << e.wert.land << "  " << e.wert.status << "  " << e.wert.minHerr << " + "
                << e.wert.minDame << "\n";
        fertig();
    });
}

void Abfrage::paare()
{
    WdsfPaarFilter f;
    f.name = a(1);
    c.paare(f, [this](const auto &e) {
        if (gut(e.fehler))
            for (const WdsfPaar &p : e.wert)
                aus << p.id << "  " << p.land << "  " << p.altersgruppe << "  " << p.name << "\n";
        fertig();
    });
}

void Abfrage::rangliste()
{
    WdsfRanglistenFilter f{a(1), a(2), a(3), {}, {}, a(4).toInt(), {}};
    c.rangliste(f, [this](const auto &e) {
        if (gut(e.fehler))
            for (const WdsfRanglistenplatz &p : e.wert)
                aus << p.platz << ".  " << p.punkte << "  " << p.land << "  " << p.name << "\n";
        fertig();
    });
}

void Abfrage::exportPersonen()
{
    c.personenExport({}, [this](const auto &e) {
        if (gut(e.fehler))
            aus << e.wert.size() << " Personen\n";
        fertig();
    });
}

void Abfrage::exportPaare()
{
    c.paareExport([this](const auto &e) {
        if (gut(e.fehler))
            aus << e.wert.size() << " Paare\n";
        fertig();
    });
}

} // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    Abfrage abfrage(app.arguments().mid(1));
    return abfrage.beginne() ? app.exec() : 2;
}
