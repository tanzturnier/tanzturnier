// HTML-Ergebnisexport (siehe htmlexport.h). Alle Zahlen kommen aus dem Kern;
// hier wird nur dargestellt. Kleine Formatierhilfen (Rundennamen, Tanzkürzel,
// Zahlformat) gibt es gleichlautend in src/druck – dort hängen sie an Qt Gui,
// deshalb hier eine eigene, schmale Fassung.
#include "html/htmlexport.h"

#include "html/seiten.h"
#include "html/textfassung.h"
#include "kern/ablauf.h"
#include "kern/equality.h"
#include "kern/ajs.h"
#include "kern/annahmen.h"
#include "kern/beschluss.h"
#include "kern/kombiniert.h"
#include "kern/namensform.h"
#include "kern/engine.h"
#include "kern/errechnetekombination.h"
#include "kern/paarsperre.h"
#include "kern/regelfassung.h"
#include "kern/auswertung.h"
#include "kern/begriffe.h"
#include "kern/freigabe.h"
#include "kern/gesamtergebnis.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/programm.h"
#include "kern/stichrunde.h"
#include "kern/verfahren.h"

#include <QDate>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QRegularExpression>
#include <QCryptographicHash>
#include <QSaveFile>

#include <array>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <map>
#include <set>

namespace tz {

using namespace htmlseiten;

namespace {

const QString kVerzeichnis = QStringLiteral(".tanzturnier-html"); // Liste der eigenen Dateien
const QStringList kBildEndungen = {QStringLiteral("png"), QStringLiteral("jpg"), QStringLiteral("jpeg"),
                                   QStringLiteral("gif"), QStringLiteral("svg"), QStringLiteral("webp")};

// Eigene Dateien eines früheren Exports erkennt das Verzeichnis; zusätzlich
// muss der Name zu diesem Muster passen, damit ein verändertes Verzeichnis
// keine fremden Dateien löschen lässt.
bool eigenerDateiname(const QString &name)
{
    static const QRegularExpression muster(QStringLiteral(
        "^(index\\.(html|txt)|ergebnisse\\.css|eigenes\\.css|logo\\.(png|jpg|jpeg|gif|svg|webp)"
        "|vorlage-[A-Za-z0-9._-]+\\.(png|jpg|jpeg|gif|svg|webp)|(zeitplan|paare|vereine|kombination-\\d+)\\.(html|txt)|turnier-\\d+(-[a-z0-9-]+)?\\.(html|txt))$"));
    return muster.match(name).hasMatch();
}

double leuchtdichte(const QString &hex)
{
    auto kanal = [&](int pos) {
        const double c = hex.mid(pos, 2).toInt(nullptr, 16) / 255.0;
        return c <= 0.03928 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * kanal(1) + 0.7152 * kanal(3) + 0.0722 * kanal(5);
}

// „HH:MM“ aus einer ISO-Zeit.
QString uhr(const std::string &iso)
{
    return iso.size() >= 16 ? q(iso.substr(11, 5)) : QStringLiteral("–");
}

// „ (+32 min)“ ab fünf Minuten Abweichung vom Plan.
QString abweichung(const Programmpunkt &x)
{
    const QDateTime soll = QDateTime::fromString(q(x.geplant), Qt::ISODate), ist = QDateTime::fromString(q(x.start), Qt::ISODate);
    const qint64 m = soll.isValid() && ist.isValid() ? soll.secsTo(ist) / 60 : 0;
    return std::abs(m) < 5 ? QString() : QStringLiteral(" <span class=\"verein\">%1%2 min</span>").arg(m > 0 ? QStringLiteral("+") : QStringLiteral("−")).arg(std::abs(m));
}

class Exporter : private Seitenbau
{
public:
    Exporter(const Veranstaltung &v, const HtmlExportOptionen &o, const QDir &ziel, const std::set<QString> &alteDateien,
             const std::map<int, QString> &alteHashes)
        : Seitenbau(v, o, stand_), text_(o.text), ziel_(ziel), alteDateien_(alteDateien), alteHashes_(alteHashes)
    {
    }

    std::map<QString, QByteArray> erzeuge(HtmlExportErgebnis &erg);
    const std::set<QString> &behalten() const { return stand_.behalten; }
    const std::map<int, QString> &hashes() const { return neueHashes_; }

private:
    Exportstand stand_;
    bool text_; // auch als Text
    std::map<QString, QByteArray> dateien_;
    QDir ziel_;
    std::set<QString> alteDateien_;
    std::map<int, QString> alteHashes_;
    std::map<int, QString> neueHashes_;

    // --- Seiten ---------------------------------------------------------------
    QString startseite(const std::map<int, Lage> &lagen) const;
    QString veranstaltungsangaben() const;
    QString wegweiser(const std::map<int, Lage> &lagen) const;
    QString turnierzeile(const Turnier &t, const Lage &l) const;
    QStringList turnierinfo(const Turnier &t, const Lage &l) const;
    QStringList sieger(const Turnier &t) const;
    QString zeitplanseite() const;
    QString programmflaeche(const Programmflaeche &f, bool prognose) const;
    QString verspaetungstext(const Programmflaeche &f) const;
    QString programmzellen(const Programmpunkt &x, bool prognose) const;
    QString ausgefallene(const std::string &tag) const;
    // Errechnete Kombination (TSO F I 6.8.3.2): erst wenn beide Turniere abgeschlossen
    // sind und ihr Ergebnis gezeigt wird. Wird eines wieder geöffnet, entfällt die Seite.
    bool kombinationZeigen(const ErrechneteKombination &k, const std::map<int, Lage> &lagen) const;
    QString kombinationsseite(const ErrechneteKombination &k) const;
    QString startlistenseite(const Turnier &t, const Lage &l) const;
    QString stil() const;

    // --- Vorlage und Formate ----------------------------------------------------
    void uebernimmLogo(HtmlExportErgebnis &erg);
    void bereiteVorlageVor(HtmlExportErgebnis &erg);
    static QString liesVorlage(const QString &pfad, bool pflicht, HtmlExportErgebnis &erg);
    void uebernimmBilder(const QDir &ordner, HtmlExportErgebnis &erg);
    void pruefePlatzhalter(HtmlExportErgebnis &erg) const;
    QString textSeite(const QString &html) const;
    // Legt eine erzeugte Seite in den gewählten Formaten ab (name: *.html).
    void legeAb(std::map<QString, QByteArray> &ziel, const QString &name, const QString &html) const;

    // --- Ablauf -----------------------------------------------------------------
    void exportiereTurnier(const Turnier &t, const Lage &l, HtmlExportErgebnis &erg);
    void behalteFruehere(const Turnier &t);
    std::map<QString, QByteArray> turnierseiten(const Turnier &t, const Lage &l) const;
    QString inhaltshash(const std::map<QString, QByteArray> &seiten) const;
};

// --- Vorlage und Formate --------------------------------------------------------

void Exporter::uebernimmLogo(HtmlExportErgebnis &erg)
{
    if (!html_ || o_.logoPfad.isEmpty())
        return;
    const QString endung = QFileInfo(o_.logoPfad).suffix().toLower();
    QFile f(o_.logoPfad);
    if (!kBildEndungen.contains(endung)) {
        erg.hinweise << QStringLiteral("Logo nicht übernommen: Dateityp „%1“ wird nicht unterstützt.").arg(endung);
    } else if (!f.open(QIODevice::ReadOnly)) {
        erg.hinweise << QStringLiteral("Logo nicht übernommen: Datei nicht lesbar.");
    } else {
        stand_.logo = QStringLiteral("logo.") + endung;
        dateien_[stand_.logo] = f.readAll();
    }
}

// Textdatei der Vorlage. `pflicht`: Fehlt sie, steht das in den Hinweisen.
QString Exporter::liesVorlage(const QString &pfad, bool pflicht, HtmlExportErgebnis &erg)
{
    constexpr qint64 kMaxText = 512 * 1024;
    QFile f(pfad);
    if (!f.exists()) {
        if (pflicht)
            erg.hinweise << QStringLiteral("Vorlage: Datei „%1“ nicht gefunden.").arg(QFileInfo(pfad).fileName());
        return {};
    }
    if (f.size() > kMaxText || !f.open(QIODevice::ReadOnly)) {
        erg.hinweise << QStringLiteral("Vorlage: Datei „%1“ nicht lesbar oder zu groß.").arg(QFileInfo(pfad).fileName());
        return {};
    }
    return QString::fromUtf8(f.readAll());
}

void Exporter::bereiteVorlageVor(HtmlExportErgebnis &erg)
{
    const HtmlVorlage &vl = o_.vorlage;
    if (!html_ || vl.leer())
        return;
    const QDir ordner(vl.ordner);
    const bool mitOrdner = !vl.ordner.isEmpty() && ordner.exists();
    if (!vl.ordner.isEmpty() && !mitOrdner)
        erg.hinweise << QStringLiteral("Vorlagenordner „%1“ nicht gefunden; Vorlage aus dem Ordner nicht übernommen.").arg(vl.ordner);
    const auto ausOrdner = [&](const QString &name) { return mitOrdner ? liesVorlage(ordner.filePath(name), false, erg) : QString(); };
    stand_.vorlageKopf = !vl.kopfHtml.trimmed().isEmpty() ? vl.kopfHtml : ausOrdner(QStringLiteral("kopf.html"));
    stand_.vorlageFuss = !vl.fussHtml.trimmed().isEmpty() ? vl.fussHtml : ausOrdner(QStringLiteral("fuss.html"));
    const QString css = !vl.cssDatei.isEmpty() ? liesVorlage(vl.cssDatei, true, erg) : ausOrdner(QStringLiteral("stil.css"));
    if (!css.trimmed().isEmpty()) {
        dateien_[kEigenerStil] = css.toUtf8();
        stand_.eigenesCss = true;
    }
    if (vl.stilErsetzen) {
        if (stand_.eigenesCss)
            stand_.standardStil = false;
        else
            erg.hinweise << QStringLiteral("Vorlage: kein eigenes CSS gefunden, der Standardstil bleibt eingebunden.");
    }
    if (mitOrdner)
        uebernimmBilder(ordner, erg);
    pruefePlatzhalter(erg);
}

void Exporter::uebernimmBilder(const QDir &ordner, HtmlExportErgebnis &erg)
{
    constexpr qint64 kMaxBild = 5 * 1024 * 1024;
    static const QRegularExpression name(QStringLiteral("^[A-Za-z0-9._-]+$"));
    for (const QFileInfo &fi : ordner.entryInfoList(QDir::Files, QDir::Name)) {
        if (!kBildEndungen.contains(fi.suffix().toLower()))
            continue;
        if (!name.match(fi.fileName()).hasMatch()) {
            erg.hinweise << QStringLiteral("Vorlage: Bild „%1“ nicht übernommen (nur Buchstaben, Ziffern, Punkt, Binde- und Unterstrich im Namen).")
                                .arg(fi.fileName());
            continue;
        }
        QFile f(fi.filePath());
        if (fi.size() > kMaxBild || !f.open(QIODevice::ReadOnly)) {
            erg.hinweise << QStringLiteral("Vorlage: Bild „%1“ nicht lesbar oder zu groß.").arg(fi.fileName());
            continue;
        }
        dateien_[QStringLiteral("vorlage-") + fi.fileName()] = f.readAll();
    }
}

void Exporter::pruefePlatzhalter(HtmlExportErgebnis &erg) const
{
    static const QRegularExpression platzhalter(QStringLiteral("\\{\\{\\s*([a-z]+)\\s*\\}\\}"));
    QStringList bekannt;
    for (const auto &p : htmlVorlagenPlatzhalter())
        bekannt << p.first;
    QStringList unbekannt;
    for (const QString &roh : {stand_.vorlageKopf, stand_.vorlageFuss}) {
        auto it = platzhalter.globalMatch(roh);
        while (it.hasNext()) {
            const QString n = it.next().captured(1);
            if (!bekannt.contains(QStringLiteral("{{%1}}").arg(n)) && !unbekannt.contains(n))
                unbekannt << n;
        }
    }
    if (!unbekannt.isEmpty())
        erg.hinweise << QStringLiteral("Vorlage: unbekannte Platzhalter bleiben unverändert stehen: %1.")
                            .arg(unbekannt.join(QStringLiteral(", ")));
}

QString Exporter::textSeite(const QString &html) const
{
    const qsizetype a = html.indexOf(QStringLiteral("<main>"));
    const qsizetype e = html.indexOf(QStringLiteral("</main>"));
    const QString inhalt = a >= 0 && e > a ? html.mid(a + 6, e - a - 6) : html;
    QString s = kopfTitel() + u'\n';
    if (const QString u = kopfUntertitel(); !u.isEmpty())
        s += u + u'\n';
    QString rumpf = htmlZuText(inhalt);
    while (rumpf.startsWith(u'\n'))
        rumpf.remove(0, 1);
    s += u'\n' + rumpf + u'\n';
    s += u'\n' + T("Stand:", "As of:") + u' ' + stand_.stand + u'\n';
    return s;
}

void Exporter::legeAb(std::map<QString, QByteArray> &ziel, const QString &name, const QString &html) const
{
    if (html_)
        ziel[name] = html.toUtf8();
    if (text_) {
        QString txt = name;
        txt.chop(5); // ".html"
        // Mit Byte-Order-Mark: Browser und ältere Editoren erkennen UTF-8 auch,
        // wenn der Webserver keinen Zeichensatz mitschickt.
        ziel[txt + QStringLiteral(".txt")] = QByteArray("\xEF\xBB\xBF") + textSeite(html).toUtf8();
    }
}

// --- Übersicht --------------------------------------------------------------------

QString Exporter::startseite(const std::map<int, Lage> &lagen) const
{
    const auto tage = turniereNachTagen(v_);
    // Der Name der Veranstaltung steht schon im Seitenkopf.
    QString s = QStringLiteral("<h1>%1</h1>\n").arg(T("Turniere und Ergebnisse", "Competitions and results"));
    s += veranstaltungsangaben() + wegweiser(lagen);
    if (v_.turniere.empty())
        s += QStringLiteral("<p class=\"leer\">%1</p>\n").arg(T("Noch keine Turniere angelegt.", "No competitions yet."));
    bool laeuft = false;
    for (const auto &[tag, indizes] : tage) {
        QString zeilen;
        for (int i : indizes) {
            const Lage &l = lagen.at(i);
            if (!l.sichtbar)
                continue;
            laeuft |= l.zustand != Turnierzustand::Abgeschlossen && l.zustand != Turnierzustand::Ausgefallen;
            zeilen += turnierzeile(v_.turniere[static_cast<std::size_t>(i)], l);
        }
        if (!zeilen.isEmpty())
            s += QStringLiteral("<section>\n<h2 id=\"tag-%2\">%1</h2>\n<ul class=\"turniere\">\n")
                     .arg(h(tag.empty() ? T("Ohne Datum", "No date") : datum(tag)), h(tag.empty() ? QStringLiteral("ohne") : q(tag)))
                 + zeilen + QStringLiteral("</ul>\n</section>\n");
    }
    return seite(QString(), QString(), s, QStringLiteral("index.html"), laeuft);
}

QString Exporter::veranstaltungsangaben() const
{
    QString dl;
    const auto zeile = [&](const QString &k, const QString &w) {
        if (!w.trimmed().isEmpty())
            dl += QStringLiteral("<div><dt>%1</dt><dd>%2</dd></div>\n").arg(h(k), h(w));
    };
    QStringList ort;
    for (const auto &x : {v_.turnierstaette.name, v_.turnierstaette.anschrift})
        if (!x.empty())
            ort << q(x);
    if (!v_.turnierstaette.plz.empty() || !v_.turnierstaette.ort.empty())
        ort << (q(v_.turnierstaette.plz) + u' ' + q(v_.turnierstaette.ort)).trimmed();
    zeile(T("Turnierstätte", "Venue"), ort.join(QStringLiteral(", ")));
    zeile(T("Veranstalter", "Organiser"), q(v_.veranstalter.name));
    zeile(T("Ausrichter", "Host"), q(v_.ausrichter.name));
    return dl.isEmpty() ? QString() : QStringLiteral("<dl class=\"angaben\">\n") + dl + QStringLiteral("</dl>\n");
}

// Verweise auf die übrigen Seiten und, bei mehreren, auf die Tage.
QString Exporter::wegweiser(const std::map<int, Lage> &lagen) const
{
    QStringList wege;
    const auto weg = [&](const QString &ziel, const QString &text) {
        wege << QStringLiteral("<li><a href=\"") + ziel + QStringLiteral("\">") + h(text) + QStringLiteral("</a></li>");
    };
    if (!programmtage(v_).empty())
        weg(kZeitplan, T("Zeitplan", "Schedule"));
    if (dateien_.count(kPaare) > 0)
        weg(kPaare, T("Alle Paare A–Z", "All couples A–Z"));
    if (dateien_.count(kVereine) > 0)
        weg(kVereine, T("Nach Vereinen", "By club"));
    for (const ErrechneteKombination &k : v_.errechneteKombinationen)
        if (dateien_.count(kombinationDatei(k)) > 0)
            weg(kombinationDatei(k), q(kombinationstitel(v_, k)));
    const auto tage = turniereNachTagen(v_);
    for (const auto &[tag, indizes] : tage)
        if (tage.size() > 1 && !tag.empty() && std::any_of(indizes.begin(), indizes.end(), [&](int i) { return lagen.at(i).sichtbar; }))
            weg(QStringLiteral("index.html#tag-") + h(q(tag)), datum(tag));
    if (wege.isEmpty())
        return {};
    return QStringLiteral("<nav class=\"unterseiten\" aria-label=\"%1\"><ul>").arg(T("Weitere Seiten", "More pages")) + wege.join(QString())
           + QStringLiteral("</ul></nav>\n");
}

QString Exporter::turnierzeile(const Turnier &t, const Lage &l) const
{
    const QStringList info = l.zustand == Turnierzustand::Ausgefallen ? QStringList() : turnierinfo(t, l);
    QString innen = QStringLiteral("<span class=\"zeit\">") + h(t.uhrzeit) + QStringLiteral("</span> <span class=\"name\">")
                    + h(turnierName(t)) + QStringLiteral("</span> <span class=\"zustand ") + zustandsKlasse(l) + QStringLiteral("\">")
                    + h(zustandsText(t, l)) + QStringLiteral("</span>");
    if (!info.isEmpty())
        innen += QStringLiteral(" <span class=\"info\">") + h(info.join(QStringLiteral(" · "))) + QStringLiteral("</span>");
    return stand_.mitSeite.count(t.id) ? QStringLiteral("<li><a href=\"") + htmlTurnierDatei(t) + QStringLiteral("\">") + innen + QStringLiteral("</a></li>\n")
                                       : QStringLiteral("<li><span class=\"ohne-seite\">") + innen + QStringLiteral("</span></li>\n");
}

// Zweite Zeile: Zahl der Starter und, wenn freigegeben, der Sieger.
QStringList Exporter::turnierinfo(const Turnier &t, const Lage &l) const
{
    QStringList info;
    if (!fuehrendesTurnier(v_, t)) { // gemeinsam getanzt: gestartet wird im führenden Turnier
        const auto gemeldet = std::count_if(t.meldungen.begin(), t.meldungen.end(), [](const Meldung &m) { return m.status != Meldestatus::Abgemeldet; });
        if (!t.runden.empty())
            info << T("%1 am Start", "%1 started").arg(gestartetePaare(t, t.runden.front()));
        else if (gemeldet)
            info << T("%1 gemeldet", "%1 entered").arg(gemeldet);
    }
    if (l.ergebnisFertig && zeigt(l, o_.phasen.ergebnis)) {
        const QStringList s = sieger(t);
        if (!s.isEmpty() && s.size() <= 2)
            info << T("Platz 1:", "1st place:") + u' ' + s.join(T(" und ", " and "));
    }
    return info;
}

QStringList Exporter::sieger(const Turnier &t) const
{
    QStringList namen;
    const Turnierendstand stand = endstandDesTurniers(v_, t); // auch gemeinsam getanzt: der Sieger dieses Turniers
    const Turnier &getanzt = *stand.getanzt;
    for (const Ergebniszeile &z : stand.ergebnis.zeilen)
        if (z.platz.von == 1) {
            const QString verein = o_.vereine ? vereinVon(getanzt, z.startnummer) : QString();
            namen << paarName(getanzt, z.startnummer) + (verein.isEmpty() ? QString() : QStringLiteral(" (") + verein + u')');
        }
    return namen;
}

QString Exporter::startlistenseite(const Turnier &t, const Lage &l) const
{
    const QString titel = T("Startliste", "Start list");
    QString s = QStringLiteral("<h1>%1 – %2</h1>\n").arg(h(turnierName(t)), h(titel));
    s += unterzeile(t) + unterseitenNav(t, l, startlisteDatei(t));
    std::vector<const Meldung *> ml;
    for (const auto &m : t.meldungen)
        ml.push_back(&m);
    // R2-DTV-1: Bei DM, Deutschland-Cup und Rangliste stehen vor dem Start keine Startnummern im Netz.
    const bool verdeckt = startnummernVerdeckt(v_, t);
    std::stable_sort(ml.begin(), ml.end(), [&](const Meldung *a, const Meldung *b) {
        if (!verdeckt)
            return a->startnummer < b->startnummer;
        const Starter *x = findeStarter(v_, a->starterId), *y = findeStarter(v_, b->starterId);
        return x && y && std::tie(x->partner.nachname, x->partner.vorname) < std::tie(y->partner.nachname, y->partner.vorname);
    });
    QString rumpf;
    int anzahl = 0;
    for (const Meldung *m : ml) {
        QString vermerk;
        if (m->status == Meldestatus::Abgemeldet)
            continue; // öffentlich steht nur, wer gemeldet ist
        ++anzahl;
        if (m->anwesenheit == Anwesenheit::FehltEntschuldigt || m->anwesenheit == Anwesenheit::FehltUnentschuldigt) {
            vermerk = T("nicht am Start", "not starting");
        } else if (m->status == Meldestatus::Nachgemeldet) {
            vermerk = T("nachgemeldet", "late entry");
        }
        if (verdeckt)
            rumpf += QStringLiteral("<tr>%1</tr>\n").arg(paarZelle(t, m->startnummer, vermerk));
        else
            rumpf += QStringLiteral("<tr id=\"t%1-sl-%2\"><th scope=\"row\" class=\"f1 zahl\">%2</th>%3</tr>\n")
                         .arg(t.id)
                         .arg(m->startnummer)
                         .arg(paarZelle(t, m->startnummer, vermerk));
    }
    s += tabelle(titel,
                 QStringLiteral("<tr>%1%2</tr>\n").arg(verdeckt ? QString() : th(T("Nr.", "No."), QStringLiteral("f1 zahl")), th(paarKopf(), QStringLiteral("paar"))),
                 rumpf);
    s += hinweis(T("%1 Paare gemeldet.", "%1 couples entered.").arg(anzahl));
    return seite(turnierName(t) + QStringLiteral(" – ") + titel, brot(&t, titel), s, startlisteDatei(t), l.phase < 2);
}

QString Exporter::stil() const
{
    static const QRegularExpression hex(QStringLiteral("^#[0-9a-fA-F]{6}$"));
    QString akzent;
    switch (o_.farbschema) {
    case HtmlFarbschema::Blau: akzent = QStringLiteral("#1d4f7a"); break;
    case HtmlFarbschema::Gruen: akzent = QStringLiteral("#1f5f3a"); break;
    case HtmlFarbschema::Rot: akzent = QStringLiteral("#8c1c24"); break;
    case HtmlFarbschema::Grau: akzent = QStringLiteral("#3d4650"); break;
    case HtmlFarbschema::Eigene:
        akzent = hex.match(o_.farbe).hasMatch() ? o_.farbe.toLower() : QStringLiteral("#1d4f7a");
        break;
    }
    const double L = leuchtdichte(akzent);
    // Schrift auf der Akzentfläche nach Kontrast; Links nur in der Akzentfarbe,
    // wenn sie auf Weiß mindestens 4,5:1 erreicht.
    const QString aufAkzent = L > 0.179 ? QStringLiteral("#111111") : QStringLiteral("#ffffff");
    const QString link = 1.05 / (L + 0.05) >= 4.5 ? akzent : QStringLiteral("#1a1a1a");
    return QStringLiteral(
               ":root{--akzent:%1;--auf-akzent:%2;--link:%3;--rand:#c9d1d9;--zebra:#f3f5f7;--kopf:#e8ecf0;--text:#1a1a1a;--leise:#4a5560}\n"
               "*{box-sizing:border-box}\n"
               "html{-webkit-text-size-adjust:100%;text-size-adjust:100%}\n"
               "body{margin:0;font-family:system-ui,-apple-system,\"Segoe UI\",Roboto,\"Helvetica Neue\",Arial,sans-serif;"
               "font-size:1rem;line-height:1.45;color:var(--text);background:#fff}\n"
               "a{color:var(--link)}\n"
               "a:focus-visible,.rahmen:focus-visible{outline:3px solid var(--akzent);outline-offset:2px}\n"
               ".kopf{background:var(--akzent);color:var(--auf-akzent)}\n"
               ".kopf-innen{max-width:64rem;margin:0 auto;padding:.75rem 1rem;display:flex;gap:.75rem;align-items:center}\n"
               ".kopf a{color:inherit;text-decoration:none}\n"
               ".kopf-titel{margin:0;font-size:1.25rem;font-weight:700}\n"
               ".kopf-unter{margin:.1rem 0 0;font-size:.95rem}\n"
               ".logo{max-height:3rem;max-width:8rem;background:#fff;border-radius:.25rem;padding:.15rem}\n"
               ".leiste{max-width:64rem;margin:0 auto;padding:.15rem 1rem;display:flex;flex-wrap:wrap;justify-content:space-between;gap:0 1rem;font-size:.9rem;color:var(--leise)}\n"
               ".brot a,.brot span,.stand a{display:inline-block;padding:.65rem .15rem}\n"
               ".stand{margin:0 0 0 auto;padding:.65rem 0}\n"
               ".stand a{padding:.65rem .3rem;margin:-.65rem 0}\n"
               "main{max-width:64rem;margin:0 auto;padding:0 1rem 1.5rem}\n"
               "h1{font-size:1.45rem;margin:.3rem 0 .5rem;overflow-wrap:break-word}\n"
               "h2{font-size:1.15rem;margin:1.4rem 0 .4rem;border-bottom:2px solid var(--akzent);padding-bottom:.15rem;scroll-margin-top:.5rem}\n"
               ".unterzeile{margin:-.3rem 0 .6rem;color:var(--leise)}\n"
               ".angaben{display:grid;grid-template-columns:repeat(auto-fit,minmax(17rem,1fr));gap:.25rem 1rem;margin:.5rem 0 1rem}\n"
               ".angaben div{display:flex;gap:.5rem}\n"
               ".angaben dt{font-weight:600;flex:0 0 7.5rem}\n"
               ".angaben dd{margin:0}\n"
               ".turniere{list-style:none;margin:0;padding:0}\n"
               ".turniere li{border-bottom:1px solid var(--rand)}\n"
               ".turniere a,.turniere .ohne-seite{display:flex;flex-wrap:wrap;gap:.1rem .75rem;align-items:baseline;padding:.7rem .25rem;min-height:2.75rem}\n"
               ".turniere a{text-decoration:none}\n"
               ".turniere a .name{text-decoration:underline}\n"
               ".turniere .zeit{font-variant-numeric:tabular-nums;color:var(--leise);min-width:3rem}\n"
               ".turniere .name{font-weight:600;flex:1 1 10rem}\n"
               ".turniere .info{flex:1 0 100%;padding-left:3.75rem;color:var(--text);font-size:.92rem}\n"
               ".zustand{font-size:.85rem;border-radius:1rem;padding:.05rem .6rem;border:1px solid currentColor}\n"
               ".z-fertig{color:#1e5e2c}.z-laeuft{color:#8a4b00;font-weight:600}.z-aus{color:#9b1c1c}.z-offen{color:var(--leise)}\n"
               ".unterseiten ul{list-style:none;display:flex;flex-wrap:wrap;gap:.4rem;padding:0;margin:.5rem 0 1rem}\n"
               ".unterseiten a,.unterseiten span{display:inline-flex;align-items:center;min-height:2.75rem;padding:.3rem .8rem;border:1px solid var(--akzent);border-radius:.3rem;text-decoration:none}\n"
               ".unterseiten span{background:var(--akzent);color:var(--auf-akzent)}\n"
               ".buchstaben a{min-width:2.75rem;justify-content:center;padding:.3rem}\n"
               // Schatten am Rand zeigen, dass die Tabelle seitlich weitergeht (nur CSS).
               ".rahmen{overflow-x:auto;margin:.4rem 0 .6rem;border:1px solid var(--rand);border-radius:.3rem;"
               "background:linear-gradient(to right,#fff 40%,rgba(255,255,255,0)) 0 0/2.5rem 100% no-repeat local,"
               "linear-gradient(to left,#fff 40%,rgba(255,255,255,0)) 100% 0/2.5rem 100% no-repeat local,"
               "linear-gradient(to right,rgba(0,0,0,.28),rgba(0,0,0,0)) 0 0/.8rem 100% no-repeat scroll,"
               "linear-gradient(to left,rgba(0,0,0,.28),rgba(0,0,0,0)) 100% 0/.8rem 100% no-repeat scroll #fff}\n"
               "table.liste{--p:4.5rem;border-collapse:separate;border-spacing:0;width:100%;font-variant-numeric:tabular-nums}\n"
               "table.platzbreit{--p:6.5rem}\n"
               "table.eng{width:auto;min-width:100%}\n"
               "caption{text-align:left;font-weight:600;padding:.4rem .6rem;background:var(--kopf)}\n"
               "th,td{padding:.4rem .55rem;text-align:left;vertical-align:top;border-bottom:1px solid var(--rand)}\n"
               "thead th{background:var(--kopf);white-space:nowrap;vertical-align:bottom}\n"
               "thead th.umbruch{white-space:normal;width:5.5rem}td.erwartet{white-space:normal;min-width:4.6rem}td.erwartet .verein{white-space:nowrap}td.programm{hyphens:auto;overflow-wrap:anywhere;min-width:5.5rem}\n"
               "tbody tr:nth-child(even)>*{background-color:rgba(29,60,90,.05)}\n"
               "tbody th{font-weight:600}\n"
               ".zahl{text-align:right;white-space:nowrap}\n"
               ".mitte{text-align:center;white-space:nowrap}table.karte .mitte{padding:.3rem 0}table.karte th:first-child{width:3.1rem}table.karte th:last-child{width:3.3rem;padding-left:0}table.karte thead th{font-size:.84rem}.fertig{opacity:.5}\n"
               ".skat{color:var(--leise)}\n"
               ".platz{font-weight:700}\n"
               ".ausgang{white-space:nowrap}\n"
               "td.f1{white-space:nowrap}\n"
               ".f1{position:sticky;left:0;z-index:1}\n"
               ".f1:not(.zahl):not(.nr){width:var(--p);min-width:var(--p);max-width:var(--p)}\n"
               ".f2{position:sticky;left:var(--p);z-index:1;border-right:1px solid var(--rand)}\n"
               "th.f1.zahl{min-width:3.2rem;border-right:1px solid var(--rand)}\n"
               "th.f1.nr{min-width:7.5rem;max-width:9rem;border-right:1px solid var(--rand)}\n"
               // Stehenbleibende Spalten müssen decken, sonst scheint der Inhalt durch.
               "tbody .f1,tbody .f2{background-color:#fff}\n"
               "tbody tr:nth-child(even)>.f1,tbody tr:nth-child(even)>.f2{background-color:var(--zebra)}\n"
               ".kurz{font-weight:400;font-size:.85em;hyphens:auto}\n"
               "th.nr .kurz{display:block;color:var(--leise);line-height:1.25}\n"
               "td.kurz,th.kurz{min-width:6rem}th.kurz{font-weight:600;font-size:1em}\n"
               "td.paar,th.paar{min-width:9.5rem}\n"
               "td.paar a{display:inline-block;padding:.15rem 0}\n"
               "td.ziele{line-height:2}td.ziele a{padding:.4rem 0}\n"
               "tbody tr.gruppe>th{background-color:var(--kopf);font-size:.9rem;padding-top:.5rem;border-top:1px solid var(--rand)}\n"
               "tr.gruppe span{position:sticky;left:.55rem}\n"
               "tr.weiter>*{font-weight:600}tr.weiter .verein{font-weight:400}\n"
               "tr.aus>*{color:var(--leise)}\n"
               "tr.summe>*{border-top:2px solid var(--rand);font-weight:600}\n"
               "tbody tr.platz1>*{font-weight:700}tr.platz1 .verein,tr.platz1 .vermerk{font-weight:400}\n"
               "tbody tr.platz1>.f1{background-color:#f6dd8d}tbody tr.platz2>.f1{background-color:#dfe3e8}tbody tr.platz3>.f1{background-color:#ecc9a6}\n"
               "tbody tr:target>*,tbody tr:target>.f1,tbody tr:target>.f2{background-color:#fff1a8}\n"
               "table.karte{width:100%;table-layout:fixed;margin:0 0 1rem;border:1px solid var(--rand);border-radius:.3rem;scroll-margin-top:.5rem}\n"
               "table.karte th,table.karte td{padding:.3rem .3rem}table.karte caption{border-radius:.3rem .3rem 0 0}\n"
               "table.karte .verein,table.karte .vermerk{font-weight:400}table.karte:target caption{background:#fff1a8}\n"
               ".einzeln{font-size:.68rem;color:var(--leise);overflow-wrap:anywhere;white-space:normal;font-family:ui-monospace,Menlo,Consolas,\"DejaVu Sans Mono\",monospace}.einzeln.wr{opacity:.75}\n"
               ".verein{color:var(--leise);font-size:.9em}\n"
               ".vermerk{font-size:.9em;color:#8a4b00}\n"
               "abbr{text-decoration:none}\n"
               ".hinweis{color:var(--leise);font-size:.92rem;margin:.3rem 0}\n"
               ".erklaerung{margin:.8rem 0;border:1px solid var(--rand);border-radius:.3rem;padding:0 .7rem}\n"
               ".erklaerung summary{cursor:pointer;font-weight:600;padding:.65rem 0}\n"
               ".erklaerung p{margin:0 0 .7rem;max-width:44rem}\n"
               ".leer{color:var(--leise)}\n"
               ".fuss{max-width:64rem;margin:0 auto;padding:1rem;font-size:.85rem;color:var(--leise);border-top:1px solid var(--rand)}\n"
               "@media (max-width:40rem){body{font-size:.95rem}main{padding:0 .7rem 1.5rem}.leiste{padding:.15rem .7rem}th,td{padding:.35rem .4rem}.angaben dt{flex-basis:7rem}"
               "table.liste{--p:4.1rem}table.platzbreit{--p:6.2rem}table.eng th,table.eng td{padding:.35rem .22rem}table.eng{--p:3.2rem}table.eng .kurz{min-width:3.8rem}.turniere .zustand{margin-left:3.75rem}.turniere .name{flex-basis:14rem}}\n"
               "@media print{.kopf{background:none;color:#000;border-bottom:2px solid #000}.brot,.unterseiten,.erklaerung,.stand a{display:none}"
               ".rahmen{overflow:visible;border:none;background:none}.f1,.f2{position:static}a{color:#000;text-decoration:none}"
               "th,td{background:none!important}section{break-inside:auto}tr,table.karte{break-inside:avoid}h2,caption,thead,.unterzeile{break-after:avoid}}\n")
        .arg(akzent, aufAkzent, link);
}

// --- Zeitplan ---------------------------------------------------------------------

// Veröffentlichter Zeitplan. Am Turniertag daneben die voraussichtlichen
// Zeiten; sie gelten nur für den Augenblick des Exports, daher der Stand oben.
QString Exporter::zeitplanseite() const
{
    const QString titel = T("Zeitplan", "Schedule");
    QString s = QStringLiteral("<h1>%1</h1>\n").arg(h(titel));
    for (const std::string &tag : programmtage(v_)) {
        const Programm p = berechneProgramm(v_, tag, stand_.jetzt, en_);
        s += QStringLiteral("<section>\n<h2>%1</h2>\n").arg(h(datum(tag)));
        if (p.prognose)
            s += QStringLiteral("<p><strong>%1</strong> %2</p>\n")
                     .arg(h(T("Stand %1 Uhr.", "As of %1.").arg(uhr(stand_.jetzt))),
                          h(T("Die voraussichtlichen Zeiten können sich seitdem geändert haben.",
                              "Expected times may have changed since then.")));
        for (const Programmflaeche &f : p.flaechen)
            s += programmflaeche(f, p.prognose);
        s += ausgefallene(tag) + QStringLiteral("</section>\n");
    }
    return seite(titel, brot(nullptr, titel), s, kZeitplan, true);
}

QString Exporter::verspaetungstext(const Programmflaeche &f) const
{
    const int m = std::abs(f.verspaetung);
    const QString wo = f.name.empty() ? QString() : T("Fläche %1: ", "Floor %1: ").arg(q(f.name));
    if (m < 5)
        return wo + T("Zurzeit im Zeitplan.", "Currently on schedule.");
    return wo + (f.verspaetung > 0 ? T("Zurzeit etwa %1 Minuten später als geplant.", "Currently about %1 minutes behind schedule.")
                                   : T("Zurzeit etwa %1 Minuten früher als geplant.", "Currently about %1 minutes ahead of schedule.")).arg(m);
}

QString Exporter::programmflaeche(const Programmflaeche &f, bool prognose) const
{
    QString s;
    if (prognose && f.verspaetungBekannt)
        s += QStringLiteral("<p>") + h(verspaetungstext(f)) + QStringLiteral("</p>\n");
    const auto naechster = std::find_if(f.punkte.begin(), f.punkte.end(), [](const Programmpunkt &x) { return x.stand != Prognosezeit::Stand::Beendet; });
    QString jetztAnker;
    if (prognose && naechster != f.punkte.end() && naechster - f.punkte.begin() > 3) {
        jetztAnker = QStringLiteral("jetzt-%1").arg(f.flaecheId);
        s += QStringLiteral("<p><a href=\"") + kZeitplan + u'#' + jetztAnker + QStringLiteral("\">") + T("Zur aktuellen Stelle", "Go to the current item")
             + QStringLiteral("</a></p>\n");
    }
    QString kopf = QStringLiteral("<tr>") + th(T("Geplant", "Scheduled"), QStringLiteral("zahl"));
    if (prognose)
        kopf += th(T("Erwartet", "Expected"), QStringLiteral("zahl"));
    kopf += th(T("Turnier", "Competition")) + th(T("Programm", "Programme")) + QStringLiteral("</tr>\n");
    QString rumpf;
    for (const Programmpunkt &x : f.punkte) {
        rumpf += !jetztAnker.isEmpty() && &x == &*naechster ? QStringLiteral("<tr id=\"%1\">").arg(jetztAnker) : QStringLiteral("<tr>");
        rumpf += programmzellen(x, prognose) + QStringLiteral("</tr>\n");
    }
    return s + tabelle(f.name.empty() ? T("Zeitplan", "Schedule") : T("Fläche %1", "Floor %1").arg(q(f.name)), kopf, rumpf);
}

QString Exporter::programmzellen(const Programmpunkt &x, bool prognose) const
{
    const auto t = std::find_if(v_.turniere.begin(), v_.turniere.end(), [&](const Turnier &y) { return y.id == x.turnierId; });
    QString name = t == v_.turniere.end() ? QString() : h(turnierName(*t));
    if (t != v_.turniere.end() && stand_.mitSeite.count(t->id))
        name = QStringLiteral("<a href=\"%1\">%2</a>").arg(htmlTurnierDatei(*t), name);
    QString zellen = td(uhr(x.geplant), QStringLiteral("zahl"));
    if (prognose)
        zellen += td(x.stand == Prognosezeit::Stand::Beendet  ? T("beendet", "finished")
                     : x.stand == Prognosezeit::Stand::Laeuft ? T("läuft seit %1", "running since %1").arg(uhr(x.start))
                                                              : uhr(x.start) + abweichung(x),
                     QStringLiteral("zahl erwartet"));
    return zellen + td(name) + td(h(x.text), QStringLiteral("programm"));
}

QString Exporter::ausgefallene(const std::string &tag) const
{
    QStringList aus;
    for (const Turnier &t : v_.turniere)
        if (t.datum == tag && !o_.ausgefalleneNichtExportieren && turnierstand(t).zustand == Turnierzustand::Ausgefallen)
            aus << turnierName(t) + (t.uhrzeit.empty() ? QString() : QStringLiteral(" (%1)").arg(q(t.uhrzeit) + (en_ ? QString() : QStringLiteral(" Uhr"))));
    if (aus.isEmpty())
        return {};
    return QStringLiteral("<p>") + h(T("Fällt aus: %1.", "Cancelled: %1.").arg(aus.join(QStringLiteral(", ")))) + QStringLiteral("</p>\n");
}

bool Exporter::kombinationZeigen(const ErrechneteKombination &k, const std::map<int, Lage> &lagen) const
{
    int fertig = 0;
    for (std::size_t i = 0; i < v_.turniere.size(); ++i)
        if (const int id = v_.turniere[i].id; id == k.standardId || id == k.lateinId) {
            const Lage &l = lagen.at(static_cast<int>(i));
            fertig += l.sichtbar && l.ergebnisFertig && zeigt(l, o_.phasen.ergebnis) ? 1 : 0;
        }
    return fertig == 2 && errechneteKombination(v_, k).hindernis.empty();
}

// Plätze im Turnier und bereinigt in einer Zelle: „4. → 2.“ (schmal, Handy).
QString Exporter::kombinationsseite(const ErrechneteKombination &k) const
{
    const auto turnier = [this](int id) -> const Turnier & {
        return *std::find_if(v_.turniere.begin(), v_.turniere.end(), [id](const Turnier &t) { return t.id == id; });
    };
    const Turnier &std_ = turnier(k.standardId), &lat = turnier(k.lateinId);
    const Bezeichnungsrahmen bezeichnungsrahmen(*this, std_);
    const Kombinationsergebnis e = errechneteKombination(v_, k);
    const QString titel = q(kombinationstitel(v_, k));
    QString s = QStringLiteral("<h1>%1</h1>\n<dl class=\"angaben\">\n").arg(h(titel));
    for (const auto &[art, t] : {std::pair{T("Standard", "Standard"), &std_}, std::pair{T("Latein", "Latin"), &lat}})
        s += QStringLiteral("<div><dt>%1</dt><dd>%2</dd></div>\n")
                 .arg(h(art), stand_.mitSeite.count(t->id) ? QStringLiteral("<a href=\"%1\">%2</a>").arg(htmlTurnierDatei(*t), h(turnierName(*t)))
                                                     : h(turnierName(*t)));
    s += QStringLiteral("</dl>\n");
    const auto nummern = [](const auto &z) {
        return z.nummerStandard == z.nummerLatein ? QString::number(z.nummerStandard)
                                                  : QStringLiteral("%1 / %2").arg(z.nummerStandard).arg(z.nummerLatein);
    };
    const auto plaetze = [this](const Platzbereich &im, const Platzbereich &bereinigt) {
        return platzOderStrich(im) + QStringLiteral(" → ") + platzOderStrich(bereinigt);
    };
    const QString kopf = QStringLiteral("<tr>") + th(T("Platz", "Rank"), QStringLiteral("f1")) + th(T("Nr.", "No."), QStringLiteral("f2 zahl"))
                         + th(paarKopf(), QStringLiteral("paar")) + th(T("Standard", "Standard"), QStringLiteral("zahl"))
                         + th(T("Latein", "Latin"), QStringLiteral("zahl")) + th(T("Summe", "Total"), QStringLiteral("zahl"))
                         + QStringLiteral("</tr>\n");
    QString rumpf;
    bool zweiNummern = false;
    for (const Kombinationszeile &z : e.zeilen) {
        zweiNummern = zweiNummern || z.nummerStandard != z.nummerLatein;
        QString summe = QString::number(z.p.doppelteSumme / 2);
        if (z.p.doppelteSumme % 2)
            summe += en_ ? QStringLiteral(".5") : QStringLiteral(",5");
        rumpf += QStringLiteral("<tr%1>").arg(z.p.platz.von <= 3 ? QStringLiteral(" class=\"platz%1\"").arg(z.p.platz.von) : QString())
                 + td(h(platzOderStrich(z.p.platz)), QStringLiteral("f1"))
                 + QStringLiteral("<th scope=\"row\" class=\"f2 zahl\">%1</th>").arg(nummern(z)) + paarZelle(std_, z.nummerStandard)
                 + td(plaetze(z.p.platzStandard, z.p.bereinigtStandard), QStringLiteral("zahl"))
                 + td(plaetze(z.p.platzLatein, z.p.bereinigtLatein), QStringLiteral("zahl")) + td(summe, QStringLiteral("zahl"))
                 + QStringLiteral("</tr>\n");
    }
    s += equalityHinweis(std_);
    s += tabelle(T("Ergebnis der errechneten Kombination", "Calculated combined result"), kopf, rumpf);
    const auto absatz = [&s](const QString &text) { s += QStringLiteral("<p class=\"hinweis\">%1</p>\n").arg(h(text)); };
    absatz(T("Errechnet nach %1 aus den beiden Turnieren: Platz im Turnier → Platz nur unter den Paaren, die in beiden gestartet "
             "sind. Diese bereinigten Plätze werden addiert, die kleinste Summe gewinnt; gleiche Summe = geteilter Platz.",
             "Calculated according to %1 from both competitions: place in the competition → place among the couples who started in "
             "both. These adjusted places are added, the lowest total wins; equal total = shared place.").arg(q(e.fundstelle)));
    if (e.mitMittelwert)
        absatz(T("Geteilte bereinigte Plätze gehen mit ihrem Mittelwert in die Summe ein.",
                 "Shared adjusted places count towards the total with their average."));
    if (zweiNummern)
        absatz(T("Nr. = Startnummer im Standard- und im Lateinturnier, wo sie verschieden sind.",
                 "No. = start number in the Standard and in the Latin competition where they differ."));
    return seite(titel, brot(nullptr, titel), s, kombinationDatei(k));
}

// --- Ablauf -----------------------------------------------------------------------

std::map<QString, QByteArray> Exporter::erzeuge(HtmlExportErgebnis &erg)
{
    const QDateTime zeit = o_.zeitstempel.isValid() ? o_.zeitstempel : QDateTime::currentDateTime();
    stand_.stand = en_ ? QLocale(QLocale::English).toString(zeit, QStringLiteral("d MMM yyyy, HH:mm"))
                       : zeit.toString(QStringLiteral("dd.MM.yyyy, HH:mm 'Uhr'"));
    stand_.jetzt = zeit.toString(Qt::ISODate).left(19).toStdString();

    uebernimmLogo(erg);
    std::map<int, Lage> lagen;
    for (std::size_t i = 0; i < v_.turniere.size(); ++i)
        lagen[static_cast<int>(i)] = lage(v_.turniere[i]);
    bereiteVorlageVor(erg);
    if (html_ && stand_.standardStil)
        dateien_[kStil] = stil().toUtf8();

    std::set<int> ids;
    for (std::size_t i = 0; i < v_.turniere.size(); ++i) {
        const Turnier &t = v_.turniere[i];
        if (ids.insert(t.id).second)
            exportiereTurnier(t, lagen[static_cast<int>(i)], erg);
        else
            erg.fehler << QStringLiteral("Turnier-ID %1 ist doppelt vergeben; nur das erste Turnier wurde exportiert.").arg(t.id);
    }
    // Zeitplan wie die Übersicht bei jedem Export, unabhängig vom Umfang.
    if (!programmtage(v_).empty())
        legeAb(dateien_, kZeitplan, zeitplanseite());
    // Wie die Übersicht bei jedem Export, damit neue Meldungen auftauchen.
    for (const bool vereine : {false, true})
        if (const QString paare = o_.paarlisten ? Paareseite(*this, lagen, vereine).html() : QString(); !paare.isEmpty())
            legeAb(dateien_, vereine ? kVereine : kPaare, paare);
    // Hängt an zwei Turnieren: ebenfalls bei jedem Export, unabhängig vom Umfang.
    for (const ErrechneteKombination &k : v_.errechneteKombinationen)
        if (kombinationZeigen(k, lagen))
            legeAb(dateien_, kombinationDatei(k), kombinationsseite(k));
    // Die Übersicht zuletzt und immer: sie verlinkt nur vorhandene Turnierseiten.
    legeAb(dateien_, QStringLiteral("index.html"), startseite(lagen));
    return dateien_;
}

void Exporter::exportiereTurnier(const Turnier &t, const Lage &l, HtmlExportErgebnis &erg)
{
    if (!imUmfang(t)) {
        behalteFruehere(t);
        return;
    }
    if (!l.seite) {
        if (l.zustand != Turnierzustand::Ausgefallen)
            erg.hinweise << QStringLiteral("„%1“: noch nicht abgeschlossen, keine Seite (Option „nur abgeschlossene Turniere“).")
                                .arg(turnierName(t));
        return;
    }
    auto seiten = turnierseiten(t, l);
    const QString hash = inhaltshash(seiten);
    neueHashes_[t.id] = hash;
    stand_.mitSeite.insert(t.id);
    const auto alt = alteHashes_.find(t.id);
    const bool unveraendert = o_.nurGeaenderte && alt != alteHashes_.end() && alt->second == hash
                              && std::all_of(seiten.begin(), seiten.end(), [&](const auto &x) { return QFile::exists(ziel_.filePath(x.first)); });
    if (unveraendert)
        erg.hinweise << QStringLiteral("„%1“: unverändert, nicht neu geschrieben.").arg(turnierName(t));
    for (auto &[name, inhalt] : seiten) {
        if (unveraendert)
            stand_.behalten.insert(name);
        else
            dateien_[name] = std::move(inhalt);
    }
}

// Außerhalb des Umfangs: frühere Seiten bleiben unverändert stehen.
void Exporter::behalteFruehere(const Turnier &t)
{
    const QString prefix = QStringLiteral("turnier-%1").arg(t.id);
    for (const QString &a : alteDateien_) {
        const bool eigene = a == prefix + QStringLiteral(".html") || a == prefix + QStringLiteral(".txt") || a.startsWith(prefix + u'-');
        if (eigene && QFile::exists(ziel_.filePath(a)))
            stand_.behalten.insert(a);
    }
    if (stand_.behalten.count(htmlTurnierDatei(t)))
        stand_.mitSeite.insert(t.id);
    if (const auto alt = alteHashes_.find(t.id); alt != alteHashes_.end())
        neueHashes_[t.id] = alt->second;
}

// Jede Seite in den gewählten Formaten; der Text entsteht aus derselben
// Seite und zeigt damit nie mehr als sie.
std::map<QString, QByteArray> Exporter::turnierseiten(const Turnier &t, const Lage &l) const
{
    std::map<QString, QByteArray> seiten;
    const Bezeichnungsrahmen bezeichnungsrahmen(*this, t);
    legeAb(seiten, htmlTurnierDatei(t), Turnierseite(*this, t, l).html());
    if (l.zustand == Turnierzustand::Ausgefallen)
        return seiten;
    if (!t.meldungen.empty() && zeigt(l, o_.phasen.startliste))
        legeAb(seiten, startlisteDatei(t), startlistenseite(t, l));
    if (wertungenZeigen(t, l))
        legeAb(seiten, wertungenDatei(t), Wertungenseite(*this, t, l).html());
    for (int ri = 0; ri < static_cast<int>(t.runden.size()); ++ri) {
        const Runde &r = t.runden[static_cast<std::size_t>(ri)];
        if (istAuswahlrunde(r)) {
            if (zeigt(l, o_.phasen.runden))
                legeAb(seiten, rundeDatei(t, ri), Kreuzrundenseite(*this, t, l, ri).html());
        } else if (endrundentabelleZeigen(t, l, r)) {
            legeAb(seiten, endrundeDatei(t, ri), Endrundenseite(*this, t, l, ri).html());
        }
    }
    return seiten;
}

// Inhalts-Hash ohne Zeitstempel: Grundlage für „nur geänderte Turniere“.
QString Exporter::inhaltshash(const std::map<QString, QByteArray> &seiten) const
{
    QCryptographicHash hash(QCryptographicHash::Sha256);
    for (const auto &[name, inhalt] : seiten) {
        hash.addData(name.toUtf8());
        hash.addData(QString::fromUtf8(inhalt).remove(stand_.stand).toUtf8());
    }
    return QString::fromLatin1(hash.result().toHex());
}

} // namespace

namespace {
template <class P> auto phasenzeilen(P &p) { return std::array{&p.deckblatt, &p.startliste, &p.ergebnis, &p.runden, &p.endrundentabelle}; }
} // namespace

QString htmlPhasenText(const HtmlPhasen &p)
{
    QStringList l;
    for (const auto *zeile : phasenzeilen(p)) {
        QString s;
        for (bool an : *zeile)
            s += an ? u'1' : u'0';
        l << s;
    }
    return l.join(u'/');
}

HtmlPhasen htmlPhasenAusText(const QString &text)
{
    static const QRegularExpression muster(QStringLiteral("^[01]{3}(/[01]{3}){4}$"));
    HtmlPhasen p;
    if (!muster.match(text).hasMatch())
        return p;
    const QStringList l = text.split(u'/');
    qsizetype z = 0;
    for (auto *zeile : phasenzeilen(p)) {
        for (std::size_t i = 0; i < 3; ++i)
            (*zeile)[i] = l.at(z).at(static_cast<qsizetype>(i)) == u'1';
        ++z;
    }
    return p;
}

QString htmlTurnierDatei(const Turnier &t) { return QStringLiteral("turnier-%1.html").arg(t.id); }

QList<QPair<QString, QString>> htmlVorlagenPlatzhalter(HtmlSprache sprache)
{
    const bool en = sprache == HtmlSprache::Englisch;
    auto T = [en](const char *de, const char *e) { return QString::fromUtf8(en ? e : de); };
    return {
        {QStringLiteral("{{titel}}"), T("Titel des Exports (sonst der Veranstaltung)", "Title of the export (or of the event)")},
        {QStringLiteral("{{untertitel}}"), T("Untertitel (sonst Datum und Ort)", "Subtitle (or date and venue)")},
        {QStringLiteral("{{seitentitel}}"), T("Titel der jeweiligen Seite", "Title of the current page")},
        {QStringLiteral("{{datum}}"), T("Datum der Veranstaltung", "Date of the event")},
        {QStringLiteral("{{ort}}"), T("Ort der Turnierstätte", "Town of the venue")},
        {QStringLiteral("{{veranstalter}}"), T("Veranstalter", "Organiser")},
        {QStringLiteral("{{ausrichter}}"), T("Ausrichter", "Host")},
        {QStringLiteral("{{stand}}"), T("Zeitpunkt des Exports", "Time of the export")},
        {QStringLiteral("{{sprache}}"), T("Sprachkürzel de oder en", "Language code de or en")},
        {QStringLiteral("{{startseite}}"), T("Link zur Übersicht (index.html)", "Link to the overview (index.html)")},
    };
}

HtmlExportPlan planeHtmlExport(const Veranstaltung &alle, const QString &zielordner, const HtmlExportOptionen &optionen)
{
    const Regelkataloglesung lesung; // darf in einem Arbeits-Thread laufen
    const OeffentlicheFassung fassung(alle);
    const Veranstaltung &v = fassung.v();
    HtmlExportPlan plan;
    plan.zielordner = zielordner;
    if (zielordner.isEmpty()) {
        plan.fehler << QStringLiteral("Zielordner „%1“ kann nicht angelegt werden.").arg(zielordner);
        return plan;
    }
    const QDir ziel(zielordner);

    // Zustand des letzten Exports: eigene Dateien und Inhalts-Hash je Turnier.
    // Zeilen „datei <name>“ und „hash <turnier-id> <sha256>“.
    std::set<QString> vorher;
    std::map<int, QString> hashes;
    {
        QFile f(ziel.filePath(kVerzeichnis));
        if (f.open(QIODevice::ReadOnly | QIODevice::Text))
            for (const QString &zeile : QString::fromUtf8(f.readAll()).split(u'\n', Qt::SkipEmptyParts)) {
                const QStringList teile = zeile.trimmed().split(u' ', Qt::SkipEmptyParts);
                if (teile.size() == 2 && teile[0] == QStringLiteral("datei"))
                    vorher.insert(teile[1]);
                else if (teile.size() == 1) // ältere Fassung: nur der Dateiname
                    vorher.insert(teile[0]);
                else if (teile.size() == 3 && teile[0] == QStringLiteral("hash"))
                    hashes[teile[1].toInt()] = teile[2];
            }
    }

    HtmlExportErgebnis meldungen;
    Exporter ex(v, optionen, ziel, vorher, hashes);
    plan.dateien = ex.erzeuge(meldungen);
    plan.fehler = meldungen.fehler;
    plan.hinweise = meldungen.hinweise;
    plan.behalten = QStringList(ex.behalten().begin(), ex.behalten().end());
    for (const QString &name : vorher)
        if (!plan.dateien.count(name) && !ex.behalten().count(name) && eigenerDateiname(name))
            plan.veraltet << name;

    std::set<QString> namen = ex.behalten();
    for (const auto &[name, inhalt] : plan.dateien)
        namen.insert(name);
    QString text;
    for (const QString &name : namen)
        text += QStringLiteral("datei %1\n").arg(name);
    for (const auto &[id, h] : ex.hashes())
        text += QStringLiteral("hash %1 %2\n").arg(id).arg(h);
    plan.verzeichnis = text.toUtf8();
    return plan;
}

QString LokalerOrdner::beschreibung() const { return QStringLiteral("lokaler Ordner"); }

HtmlExportErgebnis LokalerOrdner::uebernimm(const HtmlExportPlan &plan)
{
    HtmlExportErgebnis erg;
    erg.fehler = plan.fehler;
    erg.hinweise = plan.hinweise;
    const QDir ziel(plan.zielordner);
    if (plan.zielordner.isEmpty())
        return erg; // Fehler steht schon im Plan
    if (!QDir().mkpath(ziel.absolutePath())) {
        erg.fehler << QStringLiteral("Zielordner „%1“ kann nicht angelegt werden.").arg(plan.zielordner);
        return erg;
    }
    for (const auto &[name, inhalt] : plan.dateien) {
        QSaveFile f(ziel.filePath(name));
        if (!f.open(QIODevice::WriteOnly) || f.write(inhalt) != inhalt.size() || !f.commit()) {
            erg.fehler << QStringLiteral("„%1“ konnte nicht geschrieben werden: %2").arg(name, f.errorString());
            continue;
        }
        erg.dateien << name;
    }
    erg.behalten = plan.behalten;
    for (const QString &name : plan.veraltet)
        if (eigenerDateiname(name) && QFile::exists(ziel.filePath(name)) && QFile::remove(ziel.filePath(name)))
            erg.entfernt << name;
    {
        QSaveFile f(ziel.filePath(kVerzeichnis));
        if (!f.open(QIODevice::WriteOnly) || f.write(plan.verzeichnis) != plan.verzeichnis.size() || !f.commit())
            erg.fehler << QStringLiteral("Verzeichnis der Exportdateien konnte nicht geschrieben werden: %1").arg(f.errorString());
    }
    erg.ok = erg.fehler.isEmpty();
    return erg;
}

HtmlExportErgebnis exportiereHtml(const Veranstaltung &v, const QString &zielordner, const HtmlExportOptionen &optionen)
{
    LokalerOrdner ordner;
    return ordner.uebernimm(planeHtmlExport(v, zielordner, optionen));
}

HtmlExportOptionen liveExportOptionen(HtmlExportOptionen gespeichert, int turnierId)
{
    gespeichert.umfang = HtmlUmfang::Turnier;
    gespeichert.turnierId = turnierId;
    gespeichert.tag.clear();
    gespeichert.nurGeaenderte = true;
    gespeichert.zeitstempel = QDateTime();
    return gespeichert;
}

} // namespace tz
