// Formationen mit absoluter Wertung in ganzen Turnierabläufen: ablaufformationselbsttest.h.
#include "ablaufformationselbsttest.h"

#include "ablaufseite.h"
#include "ajsdialog.h"
#include "aufstellungsdialog.h"
#include "druckoptionen.h"
#include "hauptfenster.h"
#include "runden.h"
#include "seiten.h"
#include "turnierfenster.h"

#include "feed/feed.h"
#include "kern/ablauf.h"
#include "daten/chairkennwort.h"
#include "kern/rundenablauf.h"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QTableWidget>
#include <QTextDocumentFragment>

#include <algorithm>
#include <tuple>
#include <utility>

namespace tz::ablauf {
namespace {
QString q(const std::string &s) { return QString::fromStdString(s); }

int ersteZahl(const QString &text)
{
    static const QRegularExpression zahl(QStringLiteral("\\d+"));
    const auto m = zahl.match(text);
    return m.hasMatch() ? m.captured().toInt() : -1;
}
QList<int> nummernIn(const QJsonArray &a)
{
    QList<int> l;
    for (const QJsonValue &x : a)
        l << (x.isObject() ? x[x["number"].isUndefined() ? "startnummer" : "number"].toInt() : x.toInt());
    return l;
}
QString datei(const QString &pfad)
{
    QFile f(pfad);
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}

// Eine Tabelle aus Fenster oder Ausdruck, mit deutschen Spaltentiteln.
struct Tabelle {
    QString ueberschrift;
    QStringList kopf;
    QList<QStringList> zeilen;
    QString feld(const QStringList &z, const QString &titel) const { return z.value(kopf.indexOf(titel)); }
    int nr(const QStringList &z) const { return feld(z, QStringLiteral("Nr.")).toInt(); }
};
Tabelle tabelle(const QTableWidget *t, const QWidget *seite) // nur, was zu sehen ist
{
    Tabelle x;
    if (!t->isVisibleTo(seite))
        return x;
    for (int s = 0; s < t->columnCount(); ++s)
        x.kopf << (t->horizontalHeaderItem(s) ? t->horizontalHeaderItem(s)->text() : QString());
    for (int z = 0; z < t->rowCount(); ++z) {
        x.zeilen.emplaceBack();
        for (int s = 0; s < t->columnCount(); ++s)
            x.zeilen.last() << (t->item(z, s) ? t->item(z, s)->text() : QString());
    }
    return x;
}
QList<Tabelle> tabellen(const Dokument &d)
{
    static const QMap<QString, QString> deutsch{{"No.", "Nr."}, {"Place", "Platz"}, {"Overall", "Gesamt"}, {"Points", "Punkte"}, {"Marks", "Kreuze"}, {"Note", "Vermerk"}};
    QList<Tabelle> l;
    for (const Abschnitt &a : d.abschnitte) {
        Tabelle x;
        x.ueberschrift = a.ueberschrift;
        for (const Spalte &s : a.spalten)
            x.kopf << deutsch.value(s.titel, s.titel);
        for (const Zeile &z : a.zeilen)
            if (!z.trenner)
                x.zeilen << QStringList(z.zellen.begin(), z.zellen.end());
        l << x;
    }
    return l;
}

struct Seitenzeile { // <tr id="t1-r2-11" class="weiter">
    int nr = 0;
    QString klasse, vermerk;
    QStringList zellen;
};
QList<Seitenzeile> seitenzeilen(const QString &html, int turnier, const QString &teil)
{
    const auto text = [](const QString &h) { return QTextDocumentFragment::fromHtml(h).toPlainText().simplified(); };
    const QRegularExpression zeile(QStringLiteral("<tr id=\"t%1-%2-(\\d+)\"(?: class=\"([^\"]*)\")?>(.*?)</tr>").arg(turnier).arg(teil));
    static const QRegularExpression zelle(QStringLiteral("<t[dh][^>]*>(.*?)</t[dh]>")), vermerk(QStringLiteral("<span class=\"vermerk\">(.*?)</span>"));
    QList<Seitenzeile> l;
    for (auto i = zeile.globalMatch(html); i.hasNext();) {
        const auto m = i.next();
        l << Seitenzeile{m.captured(1).toInt(), m.captured(2), text(vermerk.match(m.captured(3)).captured(1)), {}};
        for (auto k = zelle.globalMatch(m.captured(3)); k.hasNext();)
            l.last().zellen << text(k.next().captured(1));
    }
    return l;
}

} // namespace

// Sammelt, was eine Ausgabe sagt, und schreibt es in die Form von Buehne::vergleiche.
struct Leser {
    QList<int> starter, weiter, raus, ausgefallen, disq, folge;
    QMap<int, QString> summen, plaetze;
    QStringList richter;
    int anzahl = -1, anzahlWeiter = -1;
    QList<Feld> auchLeer; // die Ausgabe sagt ausdrücklich „niemand“

    // „8.“, „9.–10.“, „8–9“; dahinter „D“, „(D)“, „DQ“: disqualifiziert, „(Rückzug)“. „weiter“ und „–“ sind kein Platz.
    void platz(int nr, const QString &text)
    {
        static const QRegularExpression form(QStringLiteral("^(\\d+)\\.?(?:–(\\d+)\\.?)?(?: \\(?(D|DQ|Rückzug)\\)?)?$"));
        const auto m = form.match(text.simplified());
        if (!m.hasMatch())
            return;
        plaetze[nr] = m.captured(2).isEmpty() || m.captured(1) == m.captured(2) ? m.captured(1) : m.captured(1) + u'-' + m.captured(2);
        if (m.captured(3).startsWith(u'D'))
            disq << nr;
    }
    void summe(int nr, const QString &text) // „0,000“ und „–“: hat nicht getanzt oder ist disqualifiziert
    {
        if (QString(text).replace(u',', u'.').toDouble() > 0)
            summen[nr] = QString(text).replace(u'.', u',');
    }
    void zeilen(const Tabelle &t)
    {
        for (const QStringList &z : t.zeilen) {
            starter << t.nr(z);
            platz(starter.last(), t.feld(z, QStringLiteral("Platz")));
            for (const char *x : {"Gesamt", "Punkte"})
                if (t.kopf.contains(QLatin1String(x)))
                    summe(starter.last(), t.feld(z, QLatin1String(x)));
        }
    }
    Bild bild() const
    {
        Bild b;
        const auto nimm = [&](Feld f, const QString &text) {
            if (!text.isEmpty() || auchLeer.contains(f))
                b[f] = text;
        };
        const auto texte = [](const QList<int> &l) {
            QStringList t;
            for (int nr : l)
                t << QString::number(nr);
            return t;
        };
        const auto liste = [&](QList<int> l) {
            std::sort(l.begin(), l.end());
            l.erase(std::unique(l.begin(), l.end()), l.end());
            return texte(l).join(u' ');
        };
        const auto werte = [](const QMap<int, QString> &m) {
            QStringList t;
            for (auto i = m.cbegin(); i != m.cend(); ++i)
                t << QStringLiteral("%1=%2").arg(i.key()).arg(i.value());
            return t.join(u' ');
        };
        nimm(Feld::Starter, liste(starter));
        nimm(Feld::Weiter, liste(weiter));
        nimm(Feld::Raus, liste(raus));
        nimm(Feld::Ausgefallen, liste(ausgefallen));
        nimm(Feld::Disqualifiziert, liste(disq));
        nimm(Feld::Heats, folge.isEmpty() ? QString() : QStringLiteral("VO: ") + texte(folge).join(QStringLiteral(" | "))); // Form wie in ablauflesenselbsttest.cpp
        nimm(Feld::Summen, werte(summen));
        nimm(Feld::Plaetze, werte(plaetze));
        QStringList wr = richter;
        wr.removeDuplicates();
        wr.sort();
        nimm(Feld::Richter, wr.join(u' '));
        nimm(Feld::Anzahl, anzahl >= 0 ? QString::number(anzahl) : QString());
        nimm(Feld::AnzahlWeiter, anzahlWeiter >= 0 ? QString::number(anzahlWeiter) : QString());
        return b;
    }
};

int Wertungsbogen::wert(const QString &wr, int nr, int k) const
{
    static const QStringList namen{"TQ", "MM", "TS", "CP"};
    const int spalte = 2 * gruppe(wr) + k;
    return anders.value(QStringLiteral("%1 %2 %3").arg(wr).arg(nr).arg(namen[spalte]), note[nr].value(spalte));
}

// --- Bedienen -------------------------------------------------------------------

void Formationsbuehne::stelleAuf()
{
    int teams = 0;
    imDialog([this] { klick(a(), QStringLiteral("Aufstellungen")); }, [&](QWidget *w) {
        auto *d = qobject_cast<AufstellungsDialog *>(w);
        if (!d)
            return false;
        for (; teams < d->teams()->count(); ++teams) {
            d->teams()->setCurrentRow(teams);
            klick(d, QStringLiteral("Alle ankreuzen"));
        }
        d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
        return true;
    });
    pruefe(teams > 0, QStringLiteral("%1 Teams aufgestellt").arg(teams));
}

void Formationsbuehne::legeFest(int toleranz, const QStringList &gruppen)
{
    imDialog([this] { klick(a(), QStringLiteral("Absolute Wertung festlegen")); }, [&](QWidget *w) {
        auto *d = qobject_cast<AjsRundenDialog *>(w);
        if (!d)
            return false;
        const auto felder = d->findChildren<QComboBox *>();
        const auto wahl = std::find_if(felder.begin(), felder.end(), [&](QComboBox *b) { return b->isVisibleTo(d) && b->findData(toleranz) > 0; });
        if (wahl == felder.end())
            return false;
        (*wahl)->setCurrentIndex((*wahl)->findData(toleranz));
        emit (*wahl)->activated((*wahl)->currentIndex());
        for (int g = 0; g < gruppen.size(); ++g)
            for (const QString &wr : gruppen[g].split(u' '))
                d->setzeGruppe(wrId(wr), g); // die Auswahlfelder der Tabelle rufen dasselbe auf; sie entstehen dabei jedes Mal neu
        klick(d, QStringLiteral("Übernehmen"));
        return true;
    });
}

void Formationsbuehne::setzeKennwort(const QString &kennwort)
{
    m_kennwort = kennwort;
    for (QAction *x : m_f.findChildren<QAction *>())
        if (x->text().remove(u'&').startsWith(QStringLiteral("Kennwort der Chairperson")))
            imDialog([x] { x->trigger(); }, [&](QWidget *w) {
                const auto felder = w->findChildren<QLineEdit *>();
                for (QLineEdit *l : felder)
                    l->setText(kennwort);
                w->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
                return !felder.isEmpty();
            });
    pruefe(hatChairKennwort(m_f.veranstaltung()), QStringLiteral("Kennwort der Chairperson gesetzt"));
}

void Formationsbuehne::erfassen(const std::function<void(AjsRundenDialog *)> &mit)
{
    if (!a()->ajsErfassenKnopf()->isVisibleTo(a()))
        klick(a(), QStringLiteral("Erfassung")); // die Digi-Übersicht liegt davor
    imDialog([this] { klick(a(), a()->ajsErfassenKnopf()->text()); }, [&](QWidget *w) {
        auto *d = qobject_cast<AjsRundenDialog *>(w);
        if (!d)
            return false;
        mit(d);
        imDialog([&] { klick(d, QStringLiteral("Übernehmen")); }, [](QWidget *) { return false; }); // fragt hier nichts
        return true;
    });
}

void Formationsbuehne::papier(const QString &wr, const Wertungsbogen &w)
{
    bool voll = false;
    erfassen([&](AjsRundenDialog *d) {
        d->waehleZettel(wrId(wr), 0);
        QTableWidget *tab = d->erfassung();
        for (int zeile = 0; zeile < tab->rowCount(); ++zeile)
            for (int k = 0; k < 2; ++k)
                if (tab->item(zeile, 1 + k)->flags().testFlag(Qt::ItemIsEditable)) // zurückgezogen: kein Feld
                    imDialog([&] { d->tippe(zeile, 1 + k, QString::number(w.wert(wr, tab->item(zeile, 0)->text().toInt(), k))); }, [&](QWidget *x) {
                        auto *f = qobject_cast<QInputDialog *>(x); // abgegebene Wertung: nur mit der Chairperson
                        if (!f || f->windowTitle() != QStringLiteral("Kennwort der Chairperson"))
                            return false;
                        ++kennwortFragen;
                        f->setTextValue(m_kennwort);
                        f->accept();
                        return true;
                    });
        voll = d->erfassungStand()->text().startsWith(QStringLiteral("Zettel vollständig"));
    });
    pruefe(voll, QStringLiteral("Papierzettel %1 erfasst").arg(wr));
}

void Formationsbuehne::digi(const QString &wr, const Wertungsbogen &w)
{
    digiSitzung(wr);
    QJsonArray runden;
    warteBis([&] { return !(runden = digiAuftrag(wr)).isEmpty(); }, 2000); // das Gerät fragt laufend nach
    if (runden.isEmpty())
        return pruefe(false, QStringLiteral("Digi %1 hat keine Runde zu werten").arg(wr));
    const QJsonObject r = runden.last().toObject();
    QJsonArray eins, zwei;
    for (const QJsonValue &nr : r["startnummern"].toArray()) {
        eins.append(w.wert(wr, nr.toInt(), 0));
        zwei.append(w.wert(wr, nr.toInt(), 1));
    }
    const QString pfad = QStringLiteral("/api/digi/v1/runde/%1/").arg(r["freigabe"].toString());
    const auto rumpf = [&] {
        return QJsonObject{{"werte", QJsonArray{eins}}, {"werte2", QJsonArray{zwei}}, {"komponenten", r["ajs"]["komponenten"]}, {"revision", ++m_revision}};
    };
    int entwurf = 0, status = 0;
    http("PUT", pfad + QStringLiteral("entwurf"), rumpf(), m_digis[wr], &entwurf);
    const QJsonObject o = http("POST", pfad + QStringLiteral("absenden"), rumpf(), m_digis[wr], &status);
    pruefe(entwurf == 200 && status == 200, QStringLiteral("Digi %1 abgesendet %2").arg(wr, o["text"].toString()));
}

void Formationsbuehne::rueckzug(int nr, const QString &art, const QString &grund)
{
    erfassen([&](AjsRundenDialog *d) {
        const auto knoepfe = d->findChildren<QPushButton *>();
        const auto k = std::find_if(knoepfe.begin(), knoepfe.end(), [](QPushButton *x) { return x->text().startsWith(QStringLiteral("Rückzug / Disqualifikation")); });
        if (k == knoepfe.end())
            return pruefe(false, QStringLiteral("kein Knopf „Rückzug / Disqualifikation …“"));
        imDialog([k] { (*k)->click(); }, [&](QWidget *y) {
            auto *f = qobject_cast<QInputDialog *>(y);
            if (!f)
                return false;
            if (auto *b = f->findChild<QComboBox *>(); b && b->isVisibleTo(f)) {
                const bool nummern = b->itemText(0).front().isDigit() || b->itemText(1).front().isDigit();
                const QString text = nummern ? QString::number(nr) : art;
                const int i = b->findText(text, Qt::MatchStartsWith);
                pruefe(i >= 0, QStringLiteral("Auswahl „%1“ in „%2“").arg(text, f->windowTitle()));
                b->setCurrentIndex(i);
            } else {
                f->setTextValue(grund);
            }
            f->accept();
            return true;
        });
    });
    // Der Digi-Server kennt den Ausfall erst mit dem nächsten Takt.
    warteBis([&] {
        return std::all_of(m_digis.keyBegin(), m_digis.keyEnd(), [&](const QString &wr) {
            const QJsonArray runden = digiAuftrag(wr);
            return runden.isEmpty() || nummernIn(runden.last()["taenze"][0]["ausgefallen"].toArray()).contains(nr);
        });
    }, 3000);
}

QStringList Formationsbuehne::folgerunde(const QString &was, const QString &gleichstand, const QStringList &erwarteteFragen)
{
    fragen.clear();
    meldungen.clear();
    QStringList knoepfe;
    const int vorher = t().ablauf.runde;
    imDialog([this] { a()->weiter(); }, [&](QWidget *x) {
        auto *d = qobject_cast<AjsRundenDialog *>(x);
        if (!d)
            return false;
        angebot.clear();
        for (const QPushButton *k : d->findChildren<QPushButton *>())
            if (k->isVisibleTo(d))
                angebot << k->text().remove(u'&');
        imDialog([&] { klick(d, QStringLiteral("Folgerunde anlegen")); }, [&](QWidget *y) {
            auto *m = qobject_cast<QMessageBox *>(y);
            if (!m || gleichstand.isEmpty())
                return false;
            meldungen << m->text();
            QAbstractButton *der = nullptr;
            for (QAbstractButton *k : m->buttons()) {
                knoepfe << k->text().remove(u'&');
                if (knoepfe.last() == gleichstand)
                    der = k;
            }
            if (der)
                der->click();
            return der != nullptr;
        });
        imDialog([&] { klick(d, QStringLiteral("Übernehmen")); }, [](QWidget *) { return false; });
        return true;
    });
    if (!gleichstand.isEmpty() && knoepfe.isEmpty())
        pruefe(false, QStringLiteral("%1: keine Rückfrage zum Gleichstand").arg(was));
    pruefe(t().ablauf.runde == vorher + 1 && fragen == erwarteteFragen,
           QStringLiteral("%1 (%2; Fragen: %3)").arg(was, meldungen.join(QStringLiteral(" · ")), fragen.isEmpty() ? QStringLiteral("keine") : fragen.join(QStringLiteral(", "))));
    return knoepfe;
}

// --- Lesen ----------------------------------------------------------------------

// Nach einer Auswahlrunde stehen in `Plaetze` nur die der Ausgeschiedenen. Listen mit allen Teams nennen auch die übrigen;
// deren Platz muss zu den Punkten derselben Liste passen und fällt dann weg. Passt er nicht, bleibt er stehen und fällt auf.
void Formationsbuehne::nurAusgeschiedene(Leser &s, int runde) const
{
    const auto &alle = t().runden;
    const auto *folge = runde + 1 < static_cast<int>(alle.size()) ? &alle[static_cast<std::size_t>(runde) + 1].startnummern : nullptr;
    const auto zahl = [](const QString &x) { return QString(x).replace(u',', u'.').toDouble(); };
    s.plaetze.removeIf([&](auto i) {
        if (folge && std::find(folge->begin(), folge->end(), i.key()) == folge->end())
            return false;
        int besser = 0, gleich = 0;
        for (const QString &x : std::as_const(s.summen)) {
            besser += zahl(x) > zahl(s.summen.value(i.key()));
            gleich += zahl(x) == zahl(s.summen.value(i.key()));
        }
        return i.value() == (gleich == 1 ? QString::number(besser + 1) : QStringLiteral("%1-%2").arg(besser + 1).arg(besser + gleich));
    });
}

QList<Ausgabe> Formationsbuehne::liesListen(int runde, bool englisch) const
{
    QList<Ausgabe> aus;
    const auto fertig = [&](const char *name, const Leser &s) { aus << Ausgabe{Quelle::Druck, QString::fromUtf8(name) + (englisch ? QStringLiteral(" (en)") : QString()), s.bild()}; };
    const auto listen = [&](Liste l) {
        return tabellen(erzeuge(m_f.veranstaltung(), {.liste = l, .turnierIndex = m_turnier, .rundenIndex = std::max(0, runde), .sprache = englisch ? DruckSprache::Englisch : DruckSprache::Deutsch}));
    };
    const int runden = static_cast<int>(t().runden.size());
    if (runde == kGesamt) {
        Leser start, korrigiert, erg, mitErgebnis, gesamt;
        for (const Tabelle &t : listen(Liste::Startliste))
            start.zeilen(t);
        fertig("Startliste", start);
        for (const Tabelle &t : listen(Liste::KorrigierteStartliste)) {
            korrigiert.zeilen(t);
            for (const QStringList &z : t.zeilen)
                if (t.kopf.contains(QStringLiteral("Vermerk")))
                    korrigiert.ausgefallen << t.nr(z);
        }
        fertig("Startliste korrigiert", korrigiert);
        for (const Tabelle &t : listen(Liste::Ergebnisliste))
            erg.zeilen(t);
        erg.starter.clear(); // ohne die Fehlenden
        erg.summen.clear();  // nur beim Finale
        fertig("Ergebnisliste", erg);
        for (const Tabelle &t : listen(Liste::StartlisteMitErgebnis))
            mitErgebnis.zeilen(t);
        fertig("Startliste mit Ergebnis", mitErgebnis);
        for (const Tabelle &t : listen(Liste::WertungstabelleGesamt)) { // je Team eine Spalte
            QStringList von, bis;
            for (const QStringList &z : t.zeilen) {
                if (z.first().startsWith(QStringLiteral("Platz von")) || z.first().startsWith(QStringLiteral("Place from")))
                    von = z;
                if (z.first().startsWith(QStringLiteral("Platz bis")) || z.first().startsWith(QStringLiteral("Place to")))
                    bis = z;
            }
            for (int s = 1; istEndrunde(runden - 1) && s < t.kopf.size(); ++s) // davor vorläufige Plätze auch der noch Tanzenden
                gesamt.platz(t.kopf[s].toInt(), bis.value(s).isEmpty() ? von.value(s) : von.value(s).replace(QRegularExpression(QStringLiteral("^(\\d+)")), QStringLiteral("\\1–") + bis[s])); // „8 D“ und „9“: „8–9 D“
        }
        fertig("Wertungstabelle gesamt", gesamt);
        return aus;
    }
    const bool finale = istEndrunde(runde);
    Leser zettel, folge, paare, wertungen, ajs;
    static const QRegularExpression wr(QStringLiteral("^(?:Wertungsrichter|Adjudicator) (\\S+)"));
    for (const Tabelle &t : listen(Liste::AjsZettel)) {
        Leser einer;
        for (const QStringList &z : t.zeilen)
            einer.folge << t.nr(z);
        zettel.richter << wr.match(t.ueberschrift).captured(1);
        fertig(qPrintable(QStringLiteral("Zettel ") + zettel.richter.last()), einer);
    }
    fertig("Zettel", zettel);
    for (const Tabelle &t : listen(Liste::AuslosungGruppen))
        for (const QStringList &z : t.zeilen)
            folge.folge << t.nr(z);
    fertig("Startfolge", folge);
    for (const Tabelle &t : listen(Liste::AuslosungPaare)) {
        QMap<int, int> stelle;
        for (const QStringList &z : t.zeilen)
            stelle[z.last().toInt()] = t.nr(z);
        paare.folge = stelle.values();
    }
    fertig("Startfolge nach Nummern", paare);
    if (runde + 1 < runden || finale) // davor noch nicht entschieden
        for (const auto &[liste, name, s] : {std::tuple{Liste::Wertungen, "Wertungen", &wertungen}, {Liste::AjsErgebnis, "Ergebnisliste AJS", &ajs}})
            if (const QList<Tabelle> l = listen(liste); !l.isEmpty() && !l.first().zeilen.isEmpty()) {
                s->auchLeer = {Feld::Disqualifiziert};
                s->zeilen(l.first());
                if (!finale)
                    nurAusgeschiedene(*s, runde);
                fertig(name, *s);
            }
    if (runde + 1 < runden) {
        Leser weiter, kreuze, raus, quali;
        for (const Tabelle &t : listen(Liste::QualifiziertePaare))
            for (const QStringList &z : t.zeilen) {
                weiter.weiter << t.nr(z);
                kreuze.summen[t.nr(z)] = t.feld(z, t.kopf.contains(QStringLiteral("Punkte")) ? QStringLiteral("Punkte") : QStringLiteral("Kreuze")).replace(u'.', u',');
            }
        fertig("Qualifizierte", weiter);
        kreuze.summen.removeIf([&](auto i) { return wertungen.summen.value(i.key()) == i.value(); }); // nur die Qualifizierten: hier verglichen
        fertig("Kreuze der Qualifizierten", kreuze);
        for (const Tabelle &t : listen(Liste::AusgeschiedenePaare))
            raus.zeilen(t);
        raus.raus = std::exchange(raus.starter, {});
        raus.summen.removeIf([&](auto i) { return wertungen.summen.value(i.key()) == i.value(); }); // nur ein Teil des Feldes: hier verglichen
        fertig("Ausgeschiedene", raus);
        const QList<Tabelle> l = listen(Liste::Qualifikationsuebersicht);
        for (const QStringList &z : l.value(runde).zeilen) { // „qualifiziert“, „ausgeschieden 10.“; englisch „qualified“, „eliminated 10“
            const int nr = l[runde].nr(z);
            const bool aus = z.last().startsWith(QStringLiteral("ausgeschieden")) || z.last().startsWith(QStringLiteral("eliminated"));
            quali.starter << nr;
            (aus ? quali.raus : quali.weiter) << nr;
            if (aus)
                quali.platz(nr, z.last().section(u' ', 1));
        }
        fertig("Qualifikationsübersicht", quali);
    }
    if (finale) {
        Leser vor, ehrung, erg, report;
        for (const Tabelle &t : listen(Liste::Vorstellungsliste))
            vor.zeilen(t);
        vor.folge = vor.starter;
        fertig("Vorstellungsliste", vor);
        for (const Tabelle &t : listen(Liste::Siegerehrungsliste))
            ehrung.zeilen(t);
        fertig("Siegerehrungsliste", ehrung);
        if (const QList<Tabelle> l = listen(Liste::Ergebnisliste); !l.isEmpty())
            erg.zeilen(l.first());
        fertig("Ergebnisliste", erg);
        for (const Tabelle &t : listen(Liste::WdsfTurnierbericht))
            for (const QStringList &z : t.zeilen) {
                if (t.ueberschrift == QStringLiteral("Adjudicators"))
                    report.richter << z.first().chopped(1); // „A)“
                if (z.first().startsWith(QStringLiteral("No. of couples danced")))
                    report.anzahl = z.value(runde + 1).toInt();
            }
        fertig("Competition Report", report);
    }
    return aus;
}

Ausgabe Formationsbuehne::liesTurnierbericht(int runde, bool englisch) const
{
    Leser s;
    // Rundennamen des englischen Berichts: „Round 1“, „Final“
    const QString name = runde == kGesamt ? QString() : !englisch ? q(rundenName(t(), runde)) : istEndrunde(runde) ? QStringLiteral("Final") : QStringLiteral("Round %1").arg(runde + 1);
    static const QStringList runden{"Runden", "Rounds"}, ausfaelle{"Ausfälle und Disqualifikationen", "Withdrawals and disqualifications"}, gemeldet{"Formationen gemeldet", "Formations entered"};
    for (const Tabelle &x : tabellen(erzeuge(m_f.veranstaltung(), {.liste = Liste::Turnierbericht, .turnierIndex = m_turnier, .rundenIndex = std::max(0, runde),
                                                                   .sprache = englisch ? DruckSprache::Englisch : DruckSprache::Deutsch})))
        for (const QStringList &z : x.zeilen) {
            if (runde == kGesamt && gemeldet.contains(z.first()))
                s.anzahl = ersteZahl(z.value(1));
            if (z.first() != name)
                continue;
            if (runden.contains(x.ueberschrift)) {
                s.anzahl = ersteZahl(z.value(1));
                s.anzahlWeiter = ersteZahl(z.value(3));
                s.auchLeer = {Feld::Ausgefallen, Feld::Disqualifiziert};
            } else if (ausfaelle.contains(x.ueberschrift)) {
                (z.value(3).startsWith(QStringLiteral("disq"), Qt::CaseInsensitive) ? s.disq : s.ausgefallen) << z.value(1).toInt();
            }
        }
    return {Quelle::Bericht, englisch ? QStringLiteral("(en)") : QString(), s.bild()};
}

QList<Ausgabe> Formationsbuehne::liesTurnierfenster(int runde)
{
    if (runde == kGesamt)
        return liesFenster(runde);
    QList<Ausgabe> aus;
    const auto fertig = [&](Quelle quelle, const char *name, const Leser &s) { aus << Ausgabe{quelle, QString::fromUtf8(name), s.bild()}; };
    AblaufSeite *seite = a();
    if (runde == t().ablauf.runde) {
        Leser kopf, los, erg;
        static const QRegularExpression zahl(QStringLiteral("\\((\\d+) ")), nur(QStringLiteral("^\\d+$"));
        kopf.anzahl = zahl.match(seite->kopf()->text()).captured(1).toInt();
        fertig(Quelle::Ablauf, "Kopf", kopf);
        if (seite->losText()->isVisibleTo(seite)) // „1. | 15 | Formation 15“, je Zelle eine Zeile
            for (const QString &x : QTextDocumentFragment::fromHtml(seite->losText()->text()).toPlainText().split(u'\n'))
                if (nur.match(x.trimmed()).hasMatch())
                    los.folge << x.trimmed().toInt();
        fertig(Quelle::Ablauf, "Startfolge", los);
        erg.zeilen(tabelle(seite->ergebnis(), seite));
        fertig(Quelle::Ablauf, "Endrundenergebnis", erg);
    }
    RundenSeite *runden = m_tf->runden();
    runden->zeigeRunde(m_turnier, runde);
    if (const Tabelle t = tabelle(runden->ajsErgebnis(), runden); !t.zeilen.isEmpty()) {
        Leser s;
        s.zeilen(t);
        if (t.kopf.contains(QStringLiteral("Weiter"))) {
            s.auchLeer = {Feld::Disqualifiziert};
            for (const QStringList &z : t.zeilen)
                (t.feld(z, QStringLiteral("Weiter")) == QStringLiteral("✓") ? s.weiter : s.raus) << t.nr(z);
        }
        if (!istEndrunde(runde))
            nurAusgeschiedene(s, runde);
        fertig(Quelle::Runden, "Ergebnis der Runde", s);
    }
    if (istEndrunde(runde)) {
        Leser s;
        m_tf->ergebnis()->zeige(m_turnier);
        s.zeilen(tabelle(m_tf->ergebnis()->ergebnis(), m_tf->ergebnis()));
        fertig(Quelle::Ergebnis, "Finale", s);
    }
    return aus;
}

QList<Ausgabe> Formationsbuehne::liesTurniertablet(int runde)
{
    if (runde == kGesamt)
        return liesTablet(runde);
    QList<Ausgabe> aus;
    const auto fertig = [&](const char *name, const Leser &s) { aus << Ausgabe{Quelle::Tablet, QString::fromUtf8(name), s.bild()}; };
    const auto teil = [&](const char *name) { return http("GET", QStringLiteral("/api/leitung/turnier/%1/%2?runde=%3").arg(t().id).arg(name).arg(runde), {}, m_tablet); };
    Leser kopf, los, stand, wertung, vor;
    kopf.anzahl = http("GET", QStringLiteral("/api/leitung/turnier/%1").arg(t().id), {}, m_tablet)["runden"].toArray().at(runde)["paare"].toInt(-1);
    fertig("Kopf", kopf);
    for (const QJsonValue &x : teil("auslosung")["taenze"].toArray())
        for (const QJsonValue &g : x["gruppen"].toArray())
            los.folge << nummernIn(g.toArray());
    fertig("Startfolge", los);
    if (const QJsonObject o = teil("zwischenstand"); o["runde"].toInt(-1) == runde) { // sonst der einer früheren Runde
        for (const char *liste : {"qualifiziert", "ausgeschieden", "kreuzsummen"})
            for (const QJsonValue &z : o[QLatin1String(liste)].toArray()) {
                const int nr = z["startnummer"].toInt();
                if (*liste == 'q')
                    stand.weiter << nr;
                else if (*liste == 'a')
                    stand.raus << nr;
                stand.summe(nr, z["kreuze"].toString());
                stand.platz(nr, z["platz"].toString());
            }
        fertig("Zwischenstand", stand);
    }
    const QJsonObject w = teil("wertung");
    for (const QJsonValue &x : w["wertungsrichter"].toArray())
        wertung.richter << x.toString();
    for (const QJsonValue &z : w["zeilen"].toArray()) {
        wertung.starter << z["startnummer"].toInt();
        wertung.summe(wertung.starter.last(), z["punkte"].toString());
        wertung.platz(wertung.starter.last(), z["platz"].toString());
    }
    if (!istEndrunde(runde))
        nurAusgeschiedene(wertung, runde);
    fertig("Wertung", wertung);
    vor.folge = nummernIn(teil("vorstellung")["zeilen"].toArray());
    fertig("Vorstellung", vor);
    return aus;
}

QList<Ausgabe> Formationsbuehne::liesSeitenUndFeed(int runde) const
{
    QList<Ausgabe> aus;
    const auto fertig = [&](Quelle quelle, const QString &name, const Leser &s) { aus << Ausgabe{quelle, name, s.bild()}; };
    const auto seite = [&](const QString &teil) { return datei(QStringLiteral("%1/turnier-%2%3.html").arg(m_web.path()).arg(t().id).arg(teil)); };
    const auto vermerk = [](Leser &s, const Seitenzeile &z) {
        if (z.vermerk.startsWith(QStringLiteral("disqualifiziert")))
            s.disq << z.nr;
        else if (!z.vermerk.isEmpty())
            s.ausgefallen << z.nr;
    };
    if (runde == kGesamt) {
        Leser start, erg;
        for (const Seitenzeile &z : seitenzeilen(seite(QStringLiteral("-startliste")), t().id, QStringLiteral("sl"))) {
            start.starter << z.nr;
            vermerk(start, z);
        }
        fertig(Quelle::Webseite, QStringLiteral("Startliste"), start);
        for (const Seitenzeile &z : seitenzeilen(seite({}), t().id, QStringLiteral("nr")))
            erg.platz(z.nr, z.zellen.value(0));
        fertig(Quelle::Webseite, QStringLiteral("Rangliste"), erg);
    } else if (const QString html = seite(QStringLiteral("-runde-%1").arg(runde + 1)); !html.isEmpty()) {
        Leser s;
        static const QRegularExpression formationen(QStringLiteral("<dt>Formationen</dt><dd>(\\d+)")), weiter(QStringLiteral("<dt>Weiter</dt><dd>(\\d+)"));
        s.anzahl = formationen.match(html).captured(1).toInt();
        if (const auto m = weiter.match(html); m.hasMatch())
            s.anzahlWeiter = m.captured(1).toInt();
        for (const Seitenzeile &z : seitenzeilen(html, t().id, QStringLiteral("r%1").arg(runde + 1))) {
            s.starter << z.nr;
            vermerk(s, z);
            if (z.klasse.isEmpty()) // noch nicht entschieden: nur, wer tanzt
                continue;
            s.auchLeer = {Feld::Ausgefallen, Feld::Disqualifiziert};
            (z.klasse == QStringLiteral("weiter") ? s.weiter : s.raus) << z.nr;
            s.summe(z.nr, z.zellen.value(2));
            s.platz(z.nr, z.zellen.value(3));
        }
        fertig(Quelle::Webseite, QStringLiteral("Runde"), s);
    }
    if (istEndrunde(runde)) {
        Leser s;
        for (const Seitenzeile &z : seitenzeilen(seite({}), t().id, QStringLiteral("er"))) {
            s.starter << z.nr;
            s.platz(z.nr, z.zellen.value(0));
            s.summe(z.nr, z.zellen.value(3));
        }
        fertig(Quelle::Webseite, QStringLiteral("Finale"), s);
    }
    const QString kopf = QStringLiteral("t%1.").arg(t().id), dieRunde = QStringLiteral("r%1.").arg(runde + 1);
    for (const FeedDokument &d : feedDokumente(m_f.veranstaltung())) {
        const QString name = d.name().mid(kopf.size());
        const bool rangliste = name.startsWith(QStringLiteral("ranking")), meldungen = name.startsWith(QStringLiteral("entries"));
        if (!d.name().startsWith(kopf) || (runde == kGesamt ? !rangliste && !meldungen : !name.startsWith(dieRunde)))
            continue;
        Leser s;
        for (const QJsonValue &tanz : d.inhalt["heats"].toArray())
            for (const QJsonValue &g : tanz.toArray())
                s.folge << nummernIn(g.toArray());
        for (const QJsonValue &z : d.inhalt[meldungen ? QStringLiteral("entries") : QStringLiteral("results")].toArray()) {
            const int nr = z["number"].toInt();
            const QString irm = z["irm"].toString();
            if (!rangliste)
                s.starter << nr;
            if (irm == QStringLiteral("DSQ"))
                s.disq << nr;
            else if (!irm.isEmpty() && !rangliste) // die Rangliste nennt Rückzüge aus allen Runden
                s.ausgefallen << nr;
            if (!z["total"].isUndefined()) {
                s.summen[nr] = QString::number(z["total"].toDouble(), 'f', 3).replace(u'.', u',');
                s.auchLeer = {Feld::Ausgefallen, Feld::Disqualifiziert};
            }
            if (!z["qualified"].isUndefined())
                (z["qualified"].toBool() ? s.weiter : s.raus) << nr;
            if (z["rank"].toInt() > 0)
                s.platz(nr, QStringLiteral("%1–%2").arg(z["rank"].toInt()).arg(z["rankTo"].toInt()));
        }
        fertig(Quelle::Feed, name, s);
    }
    return aus;
}

QList<Ausgabe> Formationsbuehne::lies(int runde)
{
    QList<Ausgabe> l = liesTurnierfenster(runde);
    for (const bool englisch : {false, true})
        l << liesListen(runde, englisch) << liesTurnierbericht(runde, englisch);
    QList<Ausgabe> geraete = liesDigis(runde);
    geraete << liesMonitor(runde);
    for (Ausgabe &a : geraete)
        if (auto h = a.bild.find(Feld::Heats); h != a.bild.end() && h->startsWith(QStringLiteral(": "))) // der Vortrag hat dort kein Kürzel
            h->prepend(QStringLiteral("VO"));
    l << liesTurniertablet(runde) << geraete << liesSeitenUndFeed(runde);
    if (!meldung.isEmpty()) {
        l << liesWdsf(runde);
        l.last().bild.remove(Feld::Summen); // die Punkte rechnet die WDSF selbst; die Wertungen dafür prüft pruefeWerte()
    }
    return l;
}

QString Formationsbuehne::startfolge(int runde)
{
    for (const Ausgabe &a : liesListen(runde, false))
        if (a.name == QStringLiteral("Startfolge"))
            return a.bild.value(Feld::Heats);
    return {};
}

void Formationsbuehne::pruefeWerte(int runde, const Wertungsbogen &w, const QString &teams, const QString &gericht, const QString &gestrichen)
{
    static const QStringList namen{"TQ", "MM", "TS", "CP"};
    QStringList fehler;
    const auto vergleiche = [&](const QString &wo, const QMap<QString, int> &ist, const QList<int> &ohne) {
        QMap<QString, int> soll;
        for (const QString &wr : gericht.split(u' '))
            for (int nr : nummern(teams))
                for (int k = 0; !ohne.contains(nr) && k < 2; ++k)
                    soll[QStringLiteral("%1 %2 %3").arg(wr).arg(nr).arg(namen[2 * w.gruppe(wr) + k])] = w.wert(wr, nr, k);
        for (auto i = soll.cbegin(); i != soll.cend(); ++i)
            if (ist.value(i.key(), -1) != i.value())
                fehler << QStringLiteral("%1: %2 „%3“ statt „%4“").arg(wo, i.key()).arg(ist.value(i.key(), -1)).arg(i.value());
        if (ist.size() != soll.size())
            fehler << QStringLiteral("%1: %2 Werte statt %3").arg(wo).arg(ist.size()).arg(soll.size());
    };
    for (const auto sprache : {DruckSprache::Deutsch, DruckSprache::Englisch}) {
        const QString wo = sprache == DruckSprache::Deutsch ? QStringLiteral("Einzelwertungen") : QStringLiteral("Einzelwertungen (en)");
        QMap<QString, int> ist;
        QStringList weg;
        for (const Tabelle &t : tabellen(erzeuge(m_f.veranstaltung(), {.liste = Liste::AjsEinzelwertungen, .turnierIndex = m_turnier, .rundenIndex = runde, .sprache = sprache})))
            for (const QStringList &z : t.zeilen)
                for (int s = 1; s < t.kopf.size(); ++s) { // „B (TQ+MM)“, darunter „[7,25] / 8,50“
                    const QStringList komponenten = t.kopf[s].section(u'(', 1).chopped(1).split(u'+'), werte = z.value(s).split(QStringLiteral(" / "), Qt::SkipEmptyParts);
                    for (int k = 0; k < werte.size(); ++k) {
                        const QString welcher = QStringLiteral("%1 %2 %3").arg(t.kopf[s].section(u' ', 0, 0)).arg(t.nr(z)).arg(komponenten.value(k));
                        ist[welcher] = qRound(QString(werte[k]).remove(u'[').remove(u']').replace(u',', u'.').toDouble() * 100);
                        if (werte[k].startsWith(u'['))
                            weg << welcher;
                    }
                }
        vergleiche(wo, ist, {});
        weg.sort();
        if (weg.join(QStringLiteral(", ")) != gestrichen)
            fehler << QStringLiteral("%1: gestrichen „%2“ statt „%3“").arg(wo, weg.join(QStringLiteral(", ")), gestrichen);
    }
    if (!meldung.isEmpty()) {
        QMap<QString, int> ist;
        QList<int> ohne; // Disqualifizierte führt die WDSF ohne Wertungen
        const QJsonObject o = QJsonDocument::fromJson(meldung).object();
        const QString name = istEndrunde(runde) ? QStringLiteral("F") : QString::number(runde + 1);
        static const QMap<QString, QString> felder{{"tq", "TQ"}, {"mm", "MM"}, {"ps", "TS"}, {"cp", "CP"}}; // die Schnittstelle nennt TS noch PS
        for (const QJsonValue &p : o["wdsf"].toArray()) {
            if (p["status"].toString() == QStringLiteral("Disqualified"))
                ohne << p["number"].toInt();
            for (const QJsonValue &r : p["rounds"].toArray())
                if (r["name"].toString() == name)
                    for (const QJsonValue &x : r["dances"][0]["scores"].toArray())
                        for (auto i = felder.cbegin(); i != felder.cend(); ++i)
                            if (!x[i.key()].isUndefined())
                                ist[QStringLiteral("%1 %2 %3").arg(o["offizielle"][QString::number(x["adjudicator"].toInt())].toString()).arg(p["number"].toInt()).arg(i.value())] = qRound(x[i.key()].toDouble() * 100);
        }
        vergleiche(QStringLiteral("WDSF"), ist, ohne);
    }
    pruefe(fehler.isEmpty(), QStringLiteral("%1: einzelne Wertungen wie auf den Zetteln%2 %3").arg(q(rundenName(t(), runde)), meldung.isEmpty() ? QString() : QStringLiteral(", auch bei der WDSF"), fehler.join(QStringLiteral("\n            "))));
}

void Formationsbuehne::pruefeOeffentlich(int offeneRunde)
{
    warteAufAusgaben();
    QMap<QString, QString> texte{{QStringLiteral("Saalmonitor"), QString::fromUtf8(QJsonDocument(http("GET", QStringLiteral("/api/monitor?sprache=de&turniere=%1&zeilen=30").arg(t().id))).toJson())}};
    for (const QString &x : QDir(m_web.path()).entryList({QStringLiteral("*.html")}))
        texte[x] = datei(m_web.filePath(x));
    QStringList fehler;
    const auto aufsteigend = [&](const QString &wo, const QList<int> &l) {
        if (l.isEmpty() || !std::is_sorted(l.begin(), l.end()))
            fehler << wo + QStringLiteral(": die Reihenfolge der Teams verrät den Stand");
    };
    const QString feedRunde = QStringLiteral("t%1.r%2.").arg(t().id).arg(offeneRunde + 1);
    for (const FeedDokument &d : feedDokumente(m_f.veranstaltung())) {
        texte[d.name()] = QString::fromUtf8(QJsonDocument(d.inhalt).toJson());
        if (d.name().startsWith(feedRunde))
            aufsteigend(d.name(), nummernIn(d.inhalt["results"].toArray()));
    }
    // Die erste Runde hat vor der Entscheidung keine Seite, das Finale nie eine.
    if (const QString html = texte.value(QStringLiteral("turnier-%1-runde-%2.html").arg(t().id).arg(offeneRunde + 1)); !html.isEmpty()) {
        QList<int> l;
        for (const Seitenzeile &z : seitenzeilen(html, t().id, QStringLiteral("r%1").arg(offeneRunde + 1)))
            l << z.nr;
        aufsteigend(QStringLiteral("Webseite"), l);
    }
    // Ein einzelner Wert liegt bis 10 und hat höchstens zwei Nachkommastellen, die Punkte eines Teams liegen darüber.
    static const QRegularExpression wert(QStringLiteral("(?<![\\d.,])(\\d|10)[.,]\\d\\d(?![\\d.,])")), komponente(QStringLiteral("\\b(TQ|MM|TS|PS|CP|scores|marks)\\b"));
    static const QRegularExpression zeit(QStringLiteral("<meta[^>]*>|<style.*?</style>"), QRegularExpression::DotMatchesEverythingOption);
    for (auto i = texte.begin(); i != texte.end(); ++i) {
        i.value().remove(zeit);
        for (const auto &muster : {wert, komponente})
            if (const auto m = muster.match(i.value()); m.hasMatch())
                fehler << QStringLiteral("%1 zeigt „%2“").arg(i.key(), i.value().mid(std::max<qsizetype>(0, m.capturedStart() - 30), 70).simplified());
    }
    pruefe(fehler.isEmpty() && texte.size() > 3, QStringLiteral("öffentlich keine einzelne Wertung und kein vorläufiger Stand (WDSF E.8.6.3) %1").arg(fehler.join(QStringLiteral("; "))));
}

// --- WDSF -----------------------------------------------------------------------

void wdsfTeam(WdsfGegenstelle &w, int wettbewerb, int nr)
{
    QJsonArray aktive, mitglieder;
    for (int i = 0; i < 16; ++i) {
        const int min = 10000000 + nr * 100 + i;
        aktive.append(QJsonObject{{"name", QStringLiteral("Vor%1").arg(i + 1)}, {"surname", QStringLiteral("Team%1").arg(nr)}, {"min", min}, {"country", "Austria"}});
        mitglieder.append(QJsonObject{{"id", QString::number(min)}, {"name", QStringLiteral("Team%1, Vor%2").arg(nr).arg(i + 1)}, {"nationality", "Austria"},
                                      {"ageGroup", "Adult"}, {"gender", i % 2 ? "Female" : "Male"}, {"status", "Active"}});
    }
    const int id = WdsfGegenstelle::teilnehmer(wettbewerb, nr), team = 300 + nr;
    const QString name = QStringLiteral("Formation %1").arg(nr);
    w.api.teilnehmer[id] = {{"id", id}, {"art", "team"}, {"competitionId", wettbewerb}, {"number", nr}, {"status", "Registered"}, {"rank", "0"}, {"name", name}, {"team", name},
                            {"teamId", team}, {"country", "Austria"}, {"athletes", aktive}};
    w.api.teams[team] = {{"id", team}, {"name", name}, {"country", "Austria"}, {"status", "Active"}, {"kind", "Formation"}, {"division", "General"}, {"age", "Adult"},
                         {"members", mitglieder}};
}

} // namespace tz::ablauf
