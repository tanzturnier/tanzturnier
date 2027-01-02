// Abfragen an die ESV von der Kommandozeile, zum Prüfen von Zugang und
// Antworten ohne die Oberfläche. Zugangsdaten und Kennschlüssel kommen aus den
// Umgebungsvariablen ESV_BENUTZER, ESV_KENNWORT, ESV_TOKEN (dazu wahlweise
// ESV_USERAGENT, die Kennung „Name/Version“ im Kopf User-Agent) und nie über die
// Kommandozeile (sie stünden in der Prozessliste und im Verlauf der Shell).
// Die Adresse aus --basis oder ESV_BASIS; die Doku der ESV nennt keine.
//
//   ESV_BENUTZER=… ESV_KENNWORT=… ESV_TOKEN=… esv_abfrage [--basis URL] <abfrage> [angaben]
//
//   pruefen                           Zugang prüfen
//   veranstaltungen
//   veranstaltung <id>                Turniere einer Veranstaltung
//   startliste <veranstaltung>
//   gesamtstartliste <wettbewerbsart> nur die Anzahl
//   uebernahme <veranstaltung>        was „Aus der ESV …“ daraus anlegen würde
//   ranglisten <id,id,…> [JJJJ-MM-TT]
//   funktionaer <personen-id> [jahr] | funktionaere [jahr]
//   aufstiegstabelle <wettbewerbsart> <jahr>
//   sende-ergebnis <turnier-id> <datei.json>
//   sende-ausfall <turnier-id> <datei.json>
//   sende-pdf <turnier-id> <datei.pdf> …
//   sende-digi <turnier-id> <runde> <datei.json>
#include "esvclient.h"
#include "esvimport.h"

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
    void veranstaltungen();
    void veranstaltung();
    void startliste();
    void gesamtstartliste();
    void uebernahme();
    void ranglisten();
    void funktionaer();
    void funktionaere();
    void aufstiegstabelle();
    // Senden; false = Datei fehlt oder ist nicht lesbar
    bool sendeErgebnis();
    bool sendeAusfall();
    bool sendeDigi();
    bool sendePdf();

    bool richteEin();
    bool sende(const QString &was);
    bool unbekannt(const QString &was);
    QString a(int i) const { return arg.value(i); }
    bool gut(const EsvFehler &f);
    void fertig();
    bool datei(const QString &pfad, QByteArray *inhalt);
    EsvRueckruf<EsvAntwort> gesendet();
    void zeigeStartliste(const EsvErgebnis<EsvStartliste> &e, bool einzeln);
    void zeigeLizenz(const EsvLizenztraeger &l);
    void zeigeJahrhinweis(int gefragt, int geliefert, const QString &ablehnung);

    QStringList arg;
    QTextStream aus{stdout}, err{stderr};
    EsvClient c;
    int ende = 0;
};

// Adresse, Kennung und Zugang; danach beginnt `arg` mit der Abfrage.
bool Abfrage::richteEin()
{
    QString basis = qEnvironmentVariable("ESV_BASIS");
    while (arg.size() >= 2 && arg.at(0).startsWith(QLatin1String("--"))) {
        if (arg.at(0) != QLatin1String("--basis")) {
            err << "Unbekannte Angabe " << arg.at(0) << "\n";
            return false;
        }
        basis = arg.at(1);
        arg = arg.mid(2);
    }
    if (arg.isEmpty()) {
        err << "Aufruf: esv_abfrage [--basis URL] <abfrage> [angaben], siehe Kopf von esv_abfrage.cpp\n";
        return false;
    }
    QString grund;
    if (const QUrl u = esvBasis(basis, &grund); !u.isValid() || !c.setzeBasis(u)) {
        err << grund << "\n";
        return false;
    }
    c.setzeKennung(qEnvironmentVariable("ESV_USERAGENT")); // „Name/Version“; leer: Tanzturnier/0
    c.setzeZugang({qEnvironmentVariable("ESV_BENUTZER"), qEnvironmentVariable("ESV_KENNWORT"), qEnvironmentVariable("ESV_TOKEN")});
    return true;
}

bool Abfrage::beginne()
{
    if (!richteEin())
        return false;
    static const QHash<QString, void (Abfrage::*)()> abfragen{
        {QStringLiteral("pruefen"), &Abfrage::pruefen},
        {QStringLiteral("veranstaltungen"), &Abfrage::veranstaltungen},
        {QStringLiteral("veranstaltung"), &Abfrage::veranstaltung},
        {QStringLiteral("startliste"), &Abfrage::startliste},
        {QStringLiteral("gesamtstartliste"), &Abfrage::gesamtstartliste},
        {QStringLiteral("uebernahme"), &Abfrage::uebernahme},
        {QStringLiteral("ranglisten"), &Abfrage::ranglisten},
        {QStringLiteral("funktionaer"), &Abfrage::funktionaer},
        {QStringLiteral("funktionaere"), &Abfrage::funktionaere},
        {QStringLiteral("aufstiegstabelle"), &Abfrage::aufstiegstabelle},
    };
    const QString was = arg.at(0);
    const auto f = abfragen.value(was);
    if (!f)
        return sende(was);
    (this->*f)();
    return true;
}

bool Abfrage::sende(const QString &was)
{
    static const QHash<QString, bool (Abfrage::*)()> arten{
        {QStringLiteral("sende-ergebnis"), &Abfrage::sendeErgebnis},
        {QStringLiteral("sende-ausfall"), &Abfrage::sendeAusfall},
        {QStringLiteral("sende-digi"), &Abfrage::sendeDigi},
        {QStringLiteral("sende-pdf"), &Abfrage::sendePdf},
    };
    const auto f = arten.value(was);
    return f ? (this->*f)() : unbekannt(was);
}

bool Abfrage::unbekannt(const QString &was)
{
    err << "Unbekannte oder unvollständige Abfrage: " << was << "\n";
    return false;
}

bool Abfrage::gut(const EsvFehler &f)
{
    if (f) {
        err << f.text << " [Code " << f.code << "]" << (f.detail.isEmpty() ? QString() : QStringLiteral(" ") + f.detail) << "\n";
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

bool Abfrage::datei(const QString &pfad, QByteArray *inhalt)
{
    QFile f(pfad);
    if (!f.open(QIODevice::ReadOnly)) {
        err << "Datei nicht lesbar: " << pfad << "\n";
        return false;
    }
    *inhalt = f.readAll();
    return true;
}

EsvRueckruf<EsvAntwort> Abfrage::gesendet()
{
    return [this](const EsvErgebnis<EsvAntwort> &e) {
        if (gut(e.fehler))
            aus << "angenommen (Code " << e.wert.code << ") " << e.wert.fehler << "\n";
        fertig();
    };
}

void Abfrage::zeigeLizenz(const EsvLizenztraeger &l)
{
    aus << l.id << "  " << l.titel << " " << l.vorname << " " << l.nachname << "  " << l.club.name << " (" << l.club.ltv.name << ")  "
        << l.lizenzen.join(QLatin1Char(' ')) << "\n";
}

void Abfrage::zeigeJahrhinweis(int gefragt, int geliefert, const QString &ablehnung)
{
    if (const QString h = esvJahrhinweis(gefragt, geliefert, ablehnung); !h.isEmpty())
        err << h << "\n";
}

// `einzeln`: mit allen Startern, sonst nur die Anzahl
void Abfrage::zeigeStartliste(const EsvErgebnis<EsvStartliste> &e, bool einzeln)
{
    if (gut(e.fehler)) {
        aus << "Status " << e.wert.status << ", " << e.wert.starter.size() << " Starter\n";
        if (einzeln)
            for (const auto &s : e.wert.starter) {
                QStringList namen, turniere;
                for (const auto &p : s.personen)
                    namen << p.vorname + QLatin1Char(' ') + p.nachname;
                for (const auto &m : s.meldungen)
                    turniere << (m.meldung ? QString() : QStringLiteral("-")) + QString::number(m.turnierId);
                aus << s.id << "  " << (s.team ? s.teamName : namen.join(QStringLiteral(" / "))) << "  " << s.club.name << "  Turniere: "
                    << turniere.join(QLatin1Char(' ')) << "\n";
            }
    }
    fertig();
}

void Abfrage::pruefen()
{
    c.pruefeVerbindung([this](bool ok, const QString &text) {
        (ok ? aus : err) << text << "\n";
        ende = ok ? 0 : 1;
        fertig();
    });
}

void Abfrage::veranstaltungen()
{
    c.veranstaltungen([this](const EsvErgebnis<QList<EsvVeranstaltungKurz>> &e) {
        if (gut(e.fehler))
            for (const auto &v : e.wert)
                aus << v.id << "  " << v.von.toString(Qt::ISODate) << " – " << v.bis.toString(Qt::ISODate) << "  " << v.ort << "  " << v.titel << "\n";
        fertig();
    });
}

void Abfrage::veranstaltung()
{
    c.veranstaltung(a(1).toInt(), [this](const EsvErgebnis<EsvVeranstaltung> &e) {
        if (gut(e.fehler)) {
            aus << e.wert.titel << ", " << e.wert.staetteName << ", " << e.wert.staetteOrt << "\n";
            for (const auto &t : e.wert.turniere)
                aus << t.id << "  " << t.von.date().toString(Qt::ISODate) << " " << t.startzeit << "  " << t.wettbewerbsart << " " << t.turnierform
                    << " " << t.startgruppe << " " << t.startklasseLiga << " " << t.turnierart << "  WR: " << t.wertungsrichter.size() << "\n";
        }
        fertig();
    });
}

void Abfrage::startliste()
{
    c.startliste(a(1).toInt(), [this](const EsvErgebnis<EsvStartliste> &e) { zeigeStartliste(e, true); });
}

void Abfrage::gesamtstartliste()
{
    c.startlisteWettbewerbsart(a(1), [this](const EsvErgebnis<EsvStartliste> &e) { zeigeStartliste(e, false); });
}

void Abfrage::uebernahme()
{
    auto *lader = new EsvVeranstaltungslader(c, qApp);
    QObject::connect(lader, &EsvVeranstaltungslader::fehlgeschlagen, qApp, [this](const QString &text) {
        err << text << "\n";
        ende = 1;
        fertig();
    });
    QObject::connect(lader, &EsvVeranstaltungslader::datenGeladen, qApp, [this](const EsvVeranstaltungsdaten &d) {
        EsvImportbericht b;
        const Veranstaltung v = veranstaltungAusEsv(d, {}, &b);
        aus << QString::fromStdString(v.titel) << ": " << b.turniere << " Turniere, " << b.starter << " Starter, " << b.meldungen
            << " Meldungen, " << b.wertungsrichter << " Wertungsrichter\n";
        for (const QString &h : b.hinweise)
            aus << "  " << h << "\n";
        fertig();
    });
    lader->ladeDaten(a(1).toInt());
}

void Abfrage::ranglisten()
{
    c.ranglisten(a(1).split(QLatin1Char(',')), QDate::fromString(a(2), Qt::ISODate), [this](const EsvErgebnis<QList<EsvRangliste>> &e) {
        if (gut(e.fehler))
            for (const auto &r : e.wert) {
                aus << r.id << ", Stand " << r.stand.toString(Qt::ISODate) << "\n";
                for (const auto &s : r.starter) {
                    QStringList namen;
                    for (const auto &p : s.personen)
                        namen << p.vorname + QLatin1Char(' ') + p.nachname;
                    aus << "  " << s.rang << ".  " << namen.join(QStringLiteral(" / ")) << "  " << s.club.name << "  " << s.punkte << "\n";
                }
            }
        fertig();
    });
}

void Abfrage::funktionaer()
{
    c.funktionaer(a(1), a(2).toInt(), [this](const EsvErgebnis<EsvLizenztraeger> &e) {
        if (gut(e.fehler)) {
            zeigeJahrhinweis(a(2).toInt(), e.jahr, e.ablehnung);
            zeigeLizenz(e.wert);
        }
        fertig();
    });
}

void Abfrage::funktionaere()
{
    c.funktionaere(a(1).toInt(), [this](const EsvErgebnis<QList<EsvLizenztraeger>> &e) {
        if (gut(e.fehler)) {
            zeigeJahrhinweis(a(1).toInt(), e.jahr, e.ablehnung);
            for (const auto &l : e.wert)
                zeigeLizenz(l);
        }
        fertig();
    });
}

void Abfrage::aufstiegstabelle()
{
    c.aufstiegstabellen(a(1), a(2).toInt(), [this](const EsvErgebnis<QList<EsvAufstiegstabellen>> &e) {
        if (gut(e.fehler))
            for (const auto &t : e.wert)
                for (const auto &tab : t.tabellen) {
                    aus << tab.startgruppen.join(QLatin1Char('/')) << " " << tab.turnierart << "\n";
                    for (const auto &k : tab.kriterien)
                        aus << "  " << k.klasse << " → " << (k.zielklasse.isEmpty() ? QStringLiteral("–") : k.zielklasse) << "  " << k.punkte
                            << " Punkte, " << k.plaetze << " Plätze bis Platz " << k.bisPlatz << (k.doppelstart ? "  (Doppelstart)" : "") << "\n";
                }
        fertig();
    });
}

bool Abfrage::sendeErgebnis()
{
    QByteArray inhalt;
    if (!datei(a(2), &inhalt))
        return unbekannt(a(0));
    c.sendeErgebnis(a(1).toInt(), inhalt, gesendet());
    return true;
}

bool Abfrage::sendeAusfall()
{
    QByteArray inhalt;
    if (!datei(a(2), &inhalt))
        return unbekannt(a(0));
    c.sendeAusfall(a(1).toInt(), inhalt, gesendet());
    return true;
}

bool Abfrage::sendeDigi()
{
    QByteArray inhalt;
    if (!datei(a(3), &inhalt))
        return unbekannt(a(0));
    c.sendeWrZettelDigital(a(1).toInt(), a(2), inhalt, gesendet());
    return true;
}

bool Abfrage::sendePdf()
{
    if (arg.size() <= 2)
        return unbekannt(a(0));
    QList<EsvPdf> pdfs;
    for (const QString &pfad : arg.mid(2)) {
        QByteArray inhalt;
        if (!datei(pfad, &inhalt))
            return false;
        pdfs << EsvPdf{QFileInfo(pfad).fileName(), inhalt};
    }
    c.sendeWrZettelPdf(a(1).toInt(), pdfs, gesendet());
    return true;
}

} // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    Abfrage abfrage(app.arguments().mid(1));
    return abfrage.beginne() ? app.exec() : 2;
}
