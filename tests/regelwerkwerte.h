// Testhilfe (Regel-Engine Schritt 4): alle Werte eines geladenen Regelwerks
// als kanonischer Text. Grundlage des Nachweises „Schema-1-Dateien laden nach
// dem Umbau des Laders mit denselben Regelwerk-Werten“: die Referenzen unter
// tests/daten/regelwerke/schema1-werte/ wurden mit dem Lader vor Schritt 4
// erzeugt (2026-12-21) und werden nicht neu erzeugt.
//
// Erfasst sind die Felder, die es vor Schritt 4 gab. Die neuen Felder für
// Abläufe (Regelwerk::ablaeufe) stehen bewusst nicht darin; sie prüft
// tst_regelwerkschema2 gesondert.
#pragma once

#include "kern/regelwerk.h"

#include <QString>
#include <QStringList>

namespace tz {

inline QString regelwerkWerteText(const Regelwerk &r)
{
    QStringList o;
    auto s = [](const std::string &x) { return QString::fromStdString(x); };
    auto texte = [&](const std::vector<std::string> &l) {
        QStringList q;
        for (const auto &x : l)
            q << s(x);
        return u'[' + q.join(u'|') + u']';
    };
    auto zahlen = [](const std::vector<int> &l) {
        QStringList q;
        for (int x : l)
            q << QString::number(x);
        return u'[' + q.join(u',') + u']';
    };
    auto jn = [](bool b) { return b ? QStringLiteral("ja") : QStringLiteral("nein"); };
    o << QStringLiteral("schema=%1").arg(r.schema) << QStringLiteral("verband=%1").arg(s(r.verband))
      << QStringLiteral("fassung=%1").arg(s(r.fassung)) << QStringLiteral("anzeigename=%1").arg(s(r.anzeigename))
      << QStringLiteral("gueltigAb=%1").arg(s(r.gueltigAb)) << QStringLiteral("gueltigBis=%1").arg(s(r.gueltigBis))
      << QStringLiteral("quelle=%1").arg(s(r.quelle)) << QStringLiteral("basiertAuf=%1").arg(s(r.basiertAuf))
      << QStringLiteral("bezeichnung=%1").arg(s(r.bezeichnung)) << QStringLiteral("stand=%1").arg(s(r.stand))
      << QStringLiteral("revision=%1").arg(r.revision) << QStringLiteral("pruefsumme=%1").arg(s(r.pruefsumme))
      << QStringLiteral("rechengrundlage=%1").arg(s(r.pruefsummeRechengrundlage))
      << QStringLiteral("inhaltLaenge=%1").arg(r.inhalt.size());
    for (const auto &w : r.wettbewerbsarten) {
        o << QStringLiteral("art %1 gruppen=%2 klassen=%3").arg(s(w.name), texte(w.startgruppen), texte(w.startklassen));
        for (const auto &t : w.turnierarten)
            o << QStringLiteral("  turnierart %1 %2").arg(s(t.name), texte(t.taenze));
        for (const auto &f : w.turnierformen)
            o << QStringLiteral("  form %1 %2 min=%3 soll=%4 zul=%5 gen=%6")
                     .arg(s(f.kuerzel), s(f.name))
                     .arg(f.wertungsrichterMin)
                     .arg(f.wertungsrichterSoll)
                     .arg(zahlen(f.wertungsrichterZulaessig), jn(f.wertungsrichterGenehmigungMoeglich));
        for (const auto &k : w.taenzeJeKlasse)
            o << QStringLiteral("  klassentaenze %1 %2 ohne=%3").arg(s(k.klasse), s(k.turnierart), texte(k.ohne)) + (k.anzahl ? QStringLiteral(" anzahl=%1").arg(k.anzahl) : QString());
        for (const auto &g : w.startklassenJeGruppe)
            o << QStringLiteral("  gruppenklassen %1 %2").arg(s(g.startgruppe), texte(g.klassen));
    }
    const Regeldaten &d = r.regeln;
    const Rundenregeln &rr = d.runden;
    for (const auto &z : rr.tabelle)
        o << QStringLiteral("runden.tabelle %1-%2 %3 %4").arg(z.von).arg(z.bis).arg(z.ersteRunde).arg(z.zweiteRunde);
    for (const auto &z : rr.wdsfOpen)
        o << QStringLiteral("runden.wdsfOpen %1-%2 %3").arg(z.von).arg(z.bis).arg(zahlen(z.zielgroessen));
    o << QStringLiteral("runden.fortsetzung=%1 teiler=%2 mindestpaare=%3 endrundePaare=%4 endrundeHoechstens=%5 generalLook=%6")
             .arg(s(rr.fortsetzung), zahlen(rr.teiler))
             .arg(rr.mindestpaare)
             .arg(rr.endrundePaare)
             .arg(rr.endrundeHoechstens)
             .arg(jn(rr.generalLook));
    for (const auto &g : rr.zwischenrundenHoechstens)
        o << QStringLiteral("runden.zwischenrundenHoechstens ab=%1 hoechstens=%2").arg(g.abPaare).arg(g.hoechstens);
    const Endrundengleichstand &g = rr.gleichstand;
    o << QStringLiteral("runden.gleichstand nachZR=%1 beiVR=%2 zrBeiVR=%3 groesstmoeglich=%4 auswahl=%5-%6 formen=%7")
             .arg(jn(g.erweiterungNachZwischenrunde))
             .arg(g.erweiterungBeiVorrundeHoechstens)
             .arg(zahlen(g.zwischenrundeBeiVorrunde))
             .arg(g.groesstmoeglicheNachZwischenrunden)
             .arg(g.auswahlVon)
             .arg(g.auswahlBis)
             .arg(texte(g.auswahlFormen));
    o << QStringLiteral("pausen minuten=%1 nachGL=%2 pflicht=%3 formen=%4")
             .arg(d.pausen.minuten)
             .arg(d.pausen.nachGeneralLook)
             .arg(s(d.pausen.pflicht), texte(d.pausen.pflichtFormen));
    o << QStringLiteral("sternchen vorhanden=%1 mindestpaare=%2 formen=%3 kreuzformel=%4")
             .arg(jn(d.sternchen.vorhanden))
             .arg(d.sternchen.mindestpaare)
             .arg(texte(d.sternchen.formen), s(d.sternchen.kreuzformel));
    for (const auto &z : d.sternchen.tabelle)
        o << QStringLiteral("sternchen.tabelle %1-%2 %3 %4").arg(z.von).arg(z.bis).arg(z.einStern).arg(z.zweiSterne);
    o << QStringLiteral("zustaendig %1 %2 %3 %4")
             .arg(s(d.zustaendig.gleichstandPlatzEins), s(d.zustaendig.ersatzVorBeginn), s(d.zustaendig.ersatzNachBeginn),
                  s(d.zustaendig.schnittgrenze));
    const Regelschalter &sc = d.schalter;
    o << QStringLiteral("schalter %1 %2 %3 %4 %5 %6 %7 %8 %9")
             .arg(jn(sc.geschlageneAusweisen), jn(sc.eigeneAufstiegsberechnung), s(sc.aufstiegstabelle),
                  jn(sc.wrUnterzahlGenehmigung), jn(sc.schrittbegrenzung), jn(sc.sonderstartVermerk), jn(sc.redance),
                  jn(sc.liftVermerkDurchWr), s(sc.dqPlatzEndrunde));
    o << QStringLiteral("startnummern %1-%2 frist=%3").arg(d.startnummerVon).arg(d.startnummerBis).arg(d.wertungszettelFristTage);
    for (const auto &[k, v] : d.verfahren)
        o << QStringLiteral("verfahren %1=%2").arg(s(k), s(v));
    o << QStringLiteral("fundstellenPraefix=%1").arg(s(d.fundstellenPraefix));
    for (const auto &[k, v] : d.fundstellen)
        o << QStringLiteral("fundstelle %1=%2").arg(s(k), s(v));
    for (const auto &x : d.offen)
        o << QStringLiteral("offen %1").arg(s(x));
    for (const auto &x : d.nichtUmgesetzt)
        o << QStringLiteral("nichtUmgesetzt %1").arg(s(x));
    const AjsRegeln &a = d.ajs;
    o << QStringLiteral("ajs vorhanden=%1 fassung=%2 verfahren=%3 quelle=%4 gruppen=%5")
             .arg(jn(a.vorhanden), s(a.fassung), s(a.verfahren), s(a.quelle), texte(a.gruppen));
    if (a.vorhanden) {
        for (const auto &k : a.komponenten)
            o << QStringLiteral("ajs.komponente %1 %2 %3 %4 %5").arg(s(k.kuerzel), s(k.name)).arg(k.gewicht).arg(k.gruppe).arg(k.wert);
        o << QStringLiteral("ajs werte=%1-%2/%3 toleranzen=%4 vorgabe=%5 grenzen=%6 rueckfall=%7 nk=%8 rundung=%9")
                 .arg(a.wertMin)
                 .arg(a.wertMax)
                 .arg(a.schritt)
                 .arg(zahlen(a.toleranzen))
                 .arg(a.toleranzVorgabe)
                 .arg(jn(a.grenzenEinschliessen), s(a.rueckfall))
                 .arg(a.nachkommastellen)
                 .arg(s(a.rundung));
        o << QStringLiteral("ajs gleichstand=%1 abzug=%2 fehlend=%3 wr=%4 gleichGross=%5 jeWr=%6/%7 startgruppen=%8 finale=%9")
                 .arg(s(a.gleichstand), s(a.abzug), s(a.fehlendeWertung), zahlen(a.wertungsrichter), jn(a.gruppenGleichGross))
                 .arg(a.werteJeWrGruppe)
                 .arg(a.werteJeWrSolo)
                 .arg(texte(a.startgruppen), texte(a.finaleTanzfolge));
        for (const auto &x : a.geltung) {
            QStringList t;
            for (const auto &[typ, h] : x.toleranz)
                t << QStringLiteral("%1:%2").arg(s(typ)).arg(h);
            o << QStringLiteral("ajs.geltung %1 %2 tol=%3 fest=%4 ermessen=%5 kommentar=%6")
                     .arg(texte(x.formen), texte(x.runden), t.join(u','), s(x.festlegung), jn(x.ermessen), s(x.kommentar));
        }
    }
    // Equality-Block (seit 2026-12-21): nur ausgeben, wenn vorhanden – die
    // Referenzen der Dateien ohne Block bleiben unverändert.
    if (const Equalityregeln &e = d.equality; e.vorhanden) {
        o << QStringLiteral("equality gueltig=%1..%2 formen=%3 serien=%4 ausgeschlossen=%5")
                 .arg(s(e.gueltigAb), s(e.gueltigBis), texte(e.turnierformen), texte(e.serien), texte(e.ausgeschlosseneFormen));
        o << QStringLiteral("equality gruppen=%1 altersfolge=%2 naechstjuengereAb=%3 mindestalter=%4 aufstieg=%5")
                 .arg(texte(e.startgruppen), texte(e.altersfolge), s(e.naechstjuengereAb))
                 .arg(e.mindestalter)
                 .arg(jn(e.aufstiegswertung));
        for (const auto &[k, v] : e.fundstellen)
            o << QStringLiteral("equality.fundstelle %1=%2").arg(s(k), s(v));
    }
    // Doppelstart-Block (Paket 1): ebenso nur, wenn vorhanden.
    if (const Doppelstartregeln &ds = d.doppelstart; ds.vorhanden) {
        o << QStringLiteral("doppelstart ausgeschlosseneKlassen=%1 meisterschaftsformen=%2")
                 .arg(texte(ds.ausgeschlosseneKlassen), texte(ds.meisterschaftsformen));
        for (const auto &z : ds.matrix) {
            QStringList st;
            for (const auto &[einst, start] : z.strittig)
                st << s(einst) + u'=' + s(start);
            o << QStringLiteral("doppelstart.matrix %1 -> %2 fs=%3 strittig=%4")
                     .arg(s(z.einstufung), texte(z.startberechtigt), s(z.fundstelle), st.join(u'|'));
        }
        for (const auto &x : ds.klassenausnahmen)
            o << QStringLiteral("doppelstart.klassenausnahme %1 %2 -> %3 %4 fs=%5")
                     .arg(texte(x.einstufungen), s(x.klasse), s(x.startgruppe), s(x.startklasse), s(x.fundstelle));
        for (const auto &[k, v] : ds.fundstellen)
            o << QStringLiteral("doppelstart.fundstelle %1=%2").arg(s(k), s(v));
    }
    // Block errechnete Kombination (2026-12-27): ebenso nur, wenn vorhanden.
    if (const Errechnungsregeln &ek = d.errechneteKombination; ek.vorhanden) {
        for (const ErrechneteMeisterschaft &m : ek.meisterschaften)
            o << QStringLiteral("errechneteKombination %1 %2 %3").arg(s(m.turnierform), s(m.startgruppe), s(m.startklasse));
        for (const auto &[k, v] : ek.fundstellen)
            o << QStringLiteral("errechneteKombination.fundstelle %1=%2").arg(s(k), s(v));
    }
    // Block kombinierter Turniere (Paket 1): ebenso nur, wenn vorhanden.
    if (const Kombinationsregeln &kb = d.kombiniert; kb.vorhanden) {
        QStringList paare;
        for (const auto &[hoch, tief] : kb.klassenpaare)
            paare << s(hoch) + u'/' + s(tief);
        o << QStringLiteral("kombiniert hoechstens=%1 gruppenfolge=%2 ueberEine=%3 klassenpaare=%4 hoehereKlasse=%5 genehmigung=%6")
                 .arg(kb.hoechstens)
                 .arg(texte(kb.gruppenfolge), jn(kb.ueberEineGruppeMitAusnahme), paare.join(u'|'),
                      jn(kb.hoehereKlasseBehaeltGesamt), jn(kb.genehmigungPflicht));
        for (const auto &b : kb.altersbereiche)
            o << QStringLiteral("kombiniert.bereich %1 %2 aeltere=%3 fs=%4")
                     .arg(s(b.name), texte(b.startgruppen), jn(b.aeltereBehaeltGesamt), s(b.fundstelle));
        for (const auto &[k, v] : kb.fundstellen)
            o << QStringLiteral("kombiniert.fundstelle %1=%2").arg(s(k), s(v));
    }
    return o.join(u'\n') + u'\n';
}

} // namespace tz
