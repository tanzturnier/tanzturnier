#include "html/seiten.h"

#include "html/seitenlogik.h"
#include "kern/kombiniert.h"
#include "kern/namensform.h"
#include "kern/stammdaten.h"

#include <algorithm>
#include <tuple>

namespace tz::htmlseiten {

namespace {

// Nachname zuerst, weil danach sortiert ist.
QString nachnameZuerst(const Person &p)
{
    return p.nachname.empty() ? q(p.vorname) : p.vorname.empty() ? q(p.nachname) : q(p.nachname) + QStringLiteral(", ") + q(p.vorname);
}

// Ziel in der Buchstabenleiste.
QString buchstabenanker(const QString &b)
{
    return b == QStringLiteral("#") ? QStringLiteral("andere") : b;
}

} // namespace

Paareseite::Paareseite(const Seitenbau &bau, const std::map<int, Lage> &lagen, bool nachVereinen)
    : Seitenbau(bau), lagen_(lagen), nachVereinen_(nachVereinen)
{
}

QString Paareseite::html()
{
    if (nachVereinen_ && !o_.vereine)
        return {};
    for (std::size_t i = 0; i < v_.turniere.size(); ++i)
        sammle(v_.turniere[i], lagen_.at(static_cast<int>(i)));
    const std::vector<Zeile> liste = zeilen();
    if (liste.empty())
        return {};
    const QString titel = nachVereinen_ ? T("Paare nach Vereinen", "Couples by club") : T("Alle Paare A–Z", "All couples A–Z");
    QStringList buchstaben;
    const QString inhalt = rumpf(liste, buchstaben);
    QString s = QStringLiteral("<h1>%1</h1>\n").arg(titel);
    if (!nachVereinen_)
        s += hinweis(T("Jedes Paar steht unter beiden Nachnamen.", "Each couple is listed under both surnames."));
    if (liste.size() > 20 && buchstaben.size() > 2)
        s += buchstabenleiste(buchstaben);
    s += tabelle(titel, QStringLiteral("<tr>") + th(nachVereinen_ ? T("Paar", "Couple") : paarKopf(), QStringLiteral("paar")) + th(T("Nr., Turnier und Stand", "No., competition and status")) + QStringLiteral("</tr>\n"), inhalt);
    const bool laeuft = std::any_of(lagen_.begin(), lagen_.end(), [](const auto &x) {
        return x.second.zustand != Turnierzustand::Abgeschlossen && x.second.zustand != Turnierzustand::Ausgefallen;
    });
    return seite(titel, brot(nullptr, titel), s, nachVereinen_ ? kVereine : kPaare, laeuft);
}

// --- Stand je Paar und Turnier --------------------------------------------------

void Paareseite::sammle(const Turnier &t, const Lage &l)
{
    if (!x_.mitSeite.count(t.id) || !l.sichtbar
        || (l.zustand != Turnierzustand::Ausgefallen && l.phase == 0 && !zeigt(l, o_.phasen.startliste)))
        return;
    const Turnierstaende x = staende(t, l);
    for (const Meldung &m : t.meldungen) {
        const Starter *s = m.status == Meldestatus::Abgemeldet ? nullptr : starterMitNummer(v_, t, m.startnummer);
        if (!s)
            continue;
        Eintrag &e = nachId_[s->id];
        e.s = s;
        e.turniere << verweis(x, t, l, m.startnummer);
    }
}

QString Paareseite::verweis(const Turnierstaende &x, const Turnier &t, const Lage &l, int nr) const
{
    const auto it = x.stand.find(nr);
    const QString text = it == x.stand.end() ? x.sonst : it->second;
    const auto her = x.herkunft.find(nr);
    const Turnier &eigenes = her == x.herkunft.end() ? t : *her->second;
    QString ziel = l.zustand == Turnierzustand::Ausgefallen ? htmlTurnierDatei(t) : paarVerweis(t, l, nr);
    if (x.imTeil.count(nr)) // sonst nicht angetreten: Startliste
        ziel = htmlTurnierDatei(x_.mitSeite.count(eigenes.id) ? eigenes : t) + QStringLiteral("#t%1-teil-%2").arg(eigenes.id).arg(nr);
    return (startnummernVerdeckt(v_, t) ? QStringLiteral("<a href=\"") // R2-DTV-1
                                        : QStringLiteral("<strong>") + QString::number(nr) + QStringLiteral("</strong> <a href=\""))
           + ziel + QStringLiteral("\">") + h(turnierName(eigenes)) + QStringLiteral("</a>")
           + (text.isEmpty() ? QString() : QStringLiteral(" <span class=\"verein\">") + h(text) + QStringLiteral("</span>"));
}

Paareseite::Turnierstaende Paareseite::staende(const Turnier &t, const Lage &l) const
{
    Turnierstaende x;
    const bool faelltAus = l.zustand == Turnierzustand::Ausgefallen;
    const bool kombiniert = !t.kombination.mitTurnierIds.empty();
    const QString naechste = l.wirdGeprueft || l.zustand == Turnierzustand::Abgeschlossen || faelltAus || !l.beginn.empty() ? QString() : naechsteRundeText(t);
    if (kombiniert)
        x.herkunft = herkunftJePaar(t);
    const bool ergebnisZeigen = zeigt(l, o_.phasen.ergebnis);
    if (ergebnisZeigen && !fuehrendesTurnier(v_, t) && ranglisteVorhanden(t, l))
        ausRangliste(x, t, l, naechste);
    if (ergebnisZeigen && kombiniert && l.ergebnisFertig)
        ausTeilergebnissen(x, t);
    if (faelltAus)
        x.sonst = T("fällt aus", "cancelled");
    else if (l.wirdGeprueft || !l.beginn.empty())
        x.sonst = zustandsText(t, l);
    else if (l.phase == 0)
        x.sonst = wann(t);
    else if (l.phase == 1)
        x.sonst = mitNaechsterRunde(zustandsText(t, l), naechste);
    return x;
}

// Kombination: Die Paare aller Teile sind im führenden gemeldet; ihr Platz
// ist der in ihrem eigenen Turnier, nicht der gemeinsame.
std::map<int, const Turnier *> Paareseite::herkunftJePaar(const Turnier &t) const
{
    std::map<int, const Turnier *> herkunft;
    for (const Meldung &m : t.meldungen)
        for (const Turnier &x : v_.turniere)
            if (x.id == (m.ursprungTurnierId ? m.ursprungTurnierId : t.id))
                herkunft[m.startnummer] = &x;
    return herkunft;
}

// Stand je Paar aus derselben Rangliste wie die Turnierseite.
void Paareseite::ausRangliste(Turnierstaende &x, const Turnier &t, const Lage &l, const QString &naechste) const
{
    const QString nochDabei = l.wirdGeprueft ? T("Ergebnis wird geprüft", "result being checked")
                              : l.zustand == Turnierzustand::Abgeschlossen
                                  ? QString()
                                  : T("noch im Turnier", "still competing") + (naechste.isEmpty() ? QString() : QStringLiteral(": ") + naechste);
    const QString mitPlatz = t.kombination.mitTurnierIds.empty() ? T("Platz %1", "Rank %1") : T("gemeinsam Platz %1", "joint rank %1");
    const std::vector<int> offen = nochImTurnier(t, l);
    for (const Ergebniszeile &z : rangliste(t, l).zeilen) {
        const bool noch = std::find(offen.begin(), offen.end(), z.startnummer) != offen.end();
        x.stand[z.startnummer] = noch ? nochDabei : z.platz.ohnePlatz() ? QString() : mitPlatz.arg(platz(z.platz));
    }
}

void Paareseite::ausTeilergebnissen(Turnierstaende &x, const Turnier &t) const
{
    for (const Teilergebnis &te : teilergebnisse(v_, t))
        for (const Teilzeile &z : te.zeilen) {
            x.imTeil.insert(z.startnummer);
            if (!z.turnier.ohnePlatz())
                x.stand[z.startnummer] = T("Platz %1", "Rank %1").arg(platz(z.turnier));
        }
}

// --- Liste ------------------------------------------------------------------------

std::vector<Paareseite::Zeile> Paareseite::zeilen() const
{
    std::vector<Zeile> liste;
    for (const auto &[id, e] : nachId_) {
        const Starter &s = *e.s;
        const QString verein = q(s.verein.name);
        if (nachVereinen_ && verein.isEmpty())
            continue;
        const QString gruppe = nachVereinen_ ? sortierschluessel(verein) : QString();
        const bool paar = s.art != StarterArt::Team && !s.partner.nachname.empty();
        const bool zwei = paar && s.art == StarterArt::Paar && !s.partnerin.nachname.empty();
        const QString a = paar ? nachnameZuerst(s.partner) : q(anzeigename(s));
        const QString b = zwei ? nachnameZuerst(s.partnerin) : QString();
        liste.push_back({gruppe, sortierschluessel(a), zwei ? a + QStringLiteral(" / ") + b : a, &e});
        if (zwei && !nachVereinen_)
            liste.push_back({gruppe, sortierschluessel(b), b + QStringLiteral(" / ") + a, &e});
    }
    std::stable_sort(liste.begin(), liste.end(), [](const Zeile &a, const Zeile &b) {
        return std::tie(a.gruppe, a.schluessel) < std::tie(b.gruppe, b.schluessel);
    });
    return liste;
}

// Füllt nebenbei die Anfangsbuchstaben in der Reihenfolge ihres Auftretens.
QString Paareseite::rumpf(const std::vector<Zeile> &liste, QStringList &buchstaben) const
{
    QString s, letzte;
    for (std::size_t i = 0; i < liste.size(); ++i) {
        const Zeile &z = liste[i];
        const Starter &starter = *z.e->s;
        const QString buchstabe = anfangsbuchstabe(nachVereinen_ ? z.gruppe : z.schluessel);
        QString id;
        if (!buchstaben.contains(buchstabe)) {
            buchstaben << buchstabe;
            id = QStringLiteral(" id=\"b-%1\"").arg(buchstabenanker(buchstabe));
        }
        if (nachVereinen_ && (i == 0 || z.gruppe != letzte)) {
            const auto anzahl = std::count_if(liste.begin(), liste.end(), [&](const Zeile &x) { return x.gruppe == z.gruppe; });
            s += gruppenzeile(q(starter.verein.name) + QStringLiteral(" (%1)").arg(anzahl), 2);
        }
        letzte = z.gruppe;
        QString zelle = h(z.name);
        if (!nachVereinen_ && o_.vereine && !starter.verein.name.empty())
            zelle += QStringLiteral("<br><span class=\"verein\">") + h(starter.verein.name) + QStringLiteral("</span>");
        s += QStringLiteral("<tr") + id + QStringLiteral("><td class=\"paar\">") + zelle + QStringLiteral("</td><td class=\"ziele\">")
             + z.e->turniere.join(QStringLiteral("<br>")) + QStringLiteral("</td></tr>\n");
    }
    return s;
}

QString Paareseite::buchstabenleiste(const QStringList &buchstaben) const
{
    QString s = QStringLiteral("<nav class=\"unterseiten buchstaben\" aria-label=\"%1\"><ul>").arg(T("Anfangsbuchstabe", "Initial letter"));
    for (const QString &b : buchstaben)
        s += QStringLiteral("<li><a href=\"") + (nachVereinen_ ? kVereine : kPaare) + QStringLiteral("#b-") + buchstabenanker(b) + QStringLiteral("\">") + b
             + QStringLiteral("</a></li>");
    return s + QStringLiteral("</ul></nav>\n");
}

} // namespace tz::htmlseiten
