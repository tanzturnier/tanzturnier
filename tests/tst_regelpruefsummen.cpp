// Prüfsummen der mitgelieferten Regeldateien festgenagelt (Regel-Engine-
// Entwurf 4.1, Entscheidung 4).
//
// ACHTUNG: Eine ausgelieferte Regeldatei wird nie geändert. Korrektur oder
// Ergänzung = neue Datei gleicher Kennung mit höherer `revision`; die alte
// Revision bleibt im Programm, damit jede Veranstaltung, die ihre Prüfsumme
// trägt, nachrechenbar bleibt. Bricht dieser Test, wurde eine Regeldatei
// geändert: als neue Revision anlegen, nicht einfach die Summe hier ändern.
//
// Bis zum ersten ausgelieferten Stand (Stichtag in 4.1) werden die Dateien
// noch gepflegt; dann die Summen hier bewusst neu eintragen (die Meldung
// nennt sie) und den Vergleichslauf (tst_vergleichslauf) prüfen.
//
// Geprüft wird auch die zweite Summe über die Rechengrundlage
// (Entscheidung 5): ändert sich nur sie nicht, war es reine Textpflege.

#include "daten/regelwerkdatei.h"

#include <QDir>
#include <QFile>
#include <QtTest>

using namespace tz;

namespace {

struct Festgenagelt {
    const char *datei;
    int revision;
    const char *pruefsumme;
    const char *rechengrundlage;
};

// Stand 2026-12-27 (aus den Dateien in regelwerk/ berechnet).
const Festgenagelt kFestgenagelt[] = {
    // Revision 2 (2026-12-27): Klasse E mit einem Tanz (F I 3.2); alles andere unverändert
    // (tst_eklasse, tst_regelwerkschema2::dtvEinzelUnveraendert).
    // Revision 1: 18a99da43192ce815469938e47e3cc38fcc1e623560175dca7cc5fe607e91945 /
    // Rechengrundlage 3fe3e9efe79e64ca16880dee4d5fffefaf1deb1c282efa74bd4e3b60c57ea3c0.
    // Revision 2: 833268ae699e4cd6c97e1c3c52af5f24d46f89e22d09a57d7f0b40c5b0d108b7 /
    // Rechengrundlage 691d63290147f1a0f82275ff7487a9d5e0769812f71fb7f14bb0f7dc11169198.
    // Revision 3 (2026-12-29): Formation mit eigenem Ablauf (Schema 2), dazu
    // Breitensportwettbewerb; Einzel unverändert (tst_vergleichslauf, tst_formation).
    {"dtv-tso-2026.json", 3, "2c2dcec4e874ac3e97b8b7ab711ec8f87d7ef7514adc55a85d6e39e43ace934e",
     "f477e9e6992d0197308914a8738de5234b8f4d668ad55987da43a39b2b1e050d"},
    // Revision 2 (2026-12-21, Paket 1): regeln.equality (TSO 2027 Anhang 8, Pilot DVET) und
    // regeln.doppelstart (TSO F I 5.3, Anhang 6) und regeln.kombiniert (F I 6.1/6.2, 7.1.10) –
    // alles vor Auslieferung, daher eine Revision.
    // Revision 1: fa89df0ad60c665042c7d83b5eefa08b2ba9d34d5ab934f8e119b02fcdbf62bd /
    // Rechengrundlage 01306fa4aa20c3a2d875fb1f21e3c5cd06357a60964c99d389bcf1011b88c7d3.
    // Revision 2: a0438a7c4464df261a444728c76b4b7bbafce237d48384b0f5cf751840df7f3b /
    // Rechengrundlage 7f2f145b710bae077e6b4c88eb9e12884a1d712442c2d976020d470a07799fab.
    // Revision 3 (2026-12-24): Schema 2, Formation und Solo-Formation (Teil G I/G II); Einzel
    // unverändert (tst_vergleichslauf).
    // Revision 3: 6d450ecdde8c0b365d303cbce4b37f8b796b150178b175b6b9ddc24fb6258ecb /
    // Rechengrundlage fb3ef01dbe14b7a56fd5503ea2021c729ad389b8da464db6a6f68ed0b0efa4cb.
    // Revision 4 (2026-12-26): Turnierablauf JMC (Formation, Small Group, Solo, Duo); alles andere
    // unverändert (tst_vergleichslauf).
    // Revision 4: a7a7ce46bc94bea60832c01a7342481e817e6930a783d15fd0eeb7d419f8abee /
    // Rechengrundlage a8142a694a0dc9fd4a9982337d79a635827f86c43a58f156d930636ddda9c937.
    // Revision 5 (2026-12-27): Einzel als Ablauf in der Datei statt aus den Regeln abgeleitet;
    // rechnet gleich (tst_vergleichslauf, tst_wertungsarten).
    // Revision 5: d28b35bbe45781a2c53573f6e748e2d29d5c34df24df30b2896adc6bf6e08d04 /
    // Rechengrundlage adc4fb962451e64c5f7d0c999981505088ca060de7fb7018ccf4a0d195ee65ed.
    // Revision 6 (2026-12-27): Klasse E mit einem Tanz (F I 3.2, 4.9.2); alles andere unverändert
    // (tst_eklasse, tst_regelwerkschema2::dtvEinzelUnveraendert).
    // Revision 6: 3d25f9d7ac64b96f159dbdbe1e46e3ed7b4b8b2c86ebf7a91b5bf1ee8cf7a031 /
    // Rechengrundlage 826da43be416b34ad4b624c52cef91eef8c59898ebeea3e7f563ccad3f20e379.
    // Revision 7 (2026-12-27): Solo und Synchro Duo Standard/Latein (F Teil III) als eigene
    // Arten mit eigenen Regeln; Mindestanteil deutscher Startender (G I 11.12, G II 61.12) und
    // Trickbegrenzung (G I 8.3) für Formationen; Ligarangliste JMC (I 23.1); vierte Zwischenrunde
    // ab 80 Paaren (F I 6.5.1.1); errechnete Kombination (F I 4.2.2, 6.8.3.2); alles andere unverändert (tst_vergleichslauf).
    // Revision 7: b3be7ed2f5e418b2c0afe564f8433bcda1cc92501ef76ab9dc0f0aa94c9c4fd7 /
    // Rechengrundlage eee3b44179077e778c553f14cb3efc24b3189985dffa0354cdcd715d4158c1e4.
    // Revision 8 (2026-12-29): Breitensportwettbewerb für Formationen (3, 5 oder 7 WR in einer
    // Gruppe); alles andere unverändert (tst_vergleichslauf, tst_formation).
    {"dtv-tso-2027.json", 8, "4fd4b3c379cdf0f91f024252f0e6bb7f3b4c6345c3eb6ad7a0247686f00ba494",
     "cf75528907a7b1958dbc59d2dd51e00f72b6c3ac0b3ff4395ad4687bc50aa87a"},
    {"wdsf-2025.json", 1, "c15d143e309fd16d5b5a2618a499306f8786e8bf11590b0c157794565ea002e9",
     "5c4f23cb5c894c9a98e3e23fdcfe004d6dd2498da53d486fe9a3cce105c7771b"},
    // Revision 2 (2026-12-24): runden.wdsfTabelle (Competition Management 2025 V2a) und Ten Dance.
    // Revision 1: 8b3036225364fd5d886a002af7cfb65c4f8614f4f4d1f7b61a56ba64fdbb9841 /
    // Rechengrundlage 244985995dd5df2a59f851ce26698ac7c5065ce51540dd45e813940ac1909fc5.
    {"wdsf-2026.json", 2, "910da8aca5cd64300fbed910407d36984635fa400ea82a0aa34b6974b1e1d9b9",
     "0bdc7ec27bdf4b1b23b07dfc0a113be7f2f7822aaa78456a3c66de10073c6af8"},
    // Revision 2 (2026-12-24): runden.wdsfTabelle (Competition Management 2025 V2a) und Ten Dance.
    // Revision 1: 5f6d6fed3b1ebbb86edb52e3f154c101fc94c4367d7bd97c40933d18dcef2cdf /
    // Rechengrundlage 72edf523310a5944a1da76ed1ab84a37bccfed64f62852151f6b16c9fddb8cfd.
    // Revision 2: 1188d85834f0a8ad29f80252c76741a107a98f137959e819c38bcca62322fa9d /
    // Rechengrundlage 50cee28574e87a7b43d41e5c27c31fbe577dd9cd52b98d85efd9caa9bdb0fa9c.
    // Revision 3 (2026-12-24): Schema 2, Formation (Teil F) mit absoluter Wertung oder Kreuzen und
    // Plätzen; Einzel unverändert (tst_vergleichslauf).
    // Revision 3: 2b1b3798dd46a6caa33c1078230d5629d7b90241290d647d588151fd75011091 /
    // Rechengrundlage dc9c4ebb85586d058b19dfb3fbafe5a120a12eaedbe7ebd279fc7f1abe3e10e1.
    // Revision 4 (2026-12-26): Solo, Synchro, Choreographic, Finale mit Solotänzen, Vorschlag der
    // Rundenfolge über 192 bzw. 280 Paare; Paare und Formation bis dahin unverändert.
    // Revision 4: da1c5a0c9cd1bd91c0a83f7dd36269b40403065b4e52e41658f6599483351b9a /
    // Rechengrundlage 7f2284defbe9d454136acfd0bea7dbde0e9b87013d418db841255c2c12e40c7c.
    // Revision 5 (2026-12-27): Einzel, Solo und Synchro Duo/Trio als Abläufe in der Datei mit den
    // zulässigen Wertungen je Runde; rechnet gleich (tst_vergleichslauf, tst_wertungsarten).
    // Revision 5: efddfb2ee14d4ea9832976d31a4a098a3d9ab6c3021b9f46aca724e0f8ed3f71 /
    // Rechengrundlage 4a6d5f172a4e5250e4d6f309b60a89559b45ee1c38b8601d4a3b0ba80acc3978.
    // Revision 6 (2026-12-28): Formation mit Mindestzahl eigener Staatsangehöriger (F.1.2) und Start
    // in nur einem Team (F.1.1), beides nur Warnungen; rechnet gleich (tst_vergleichslauf).
    {"wdsf-2027.json", 6, "5f319a7d4bfb3f4fb9d36e846e0ff2e06191f0e751a35156fbf7a52fc2c981fd",
     "303e18cef8709f94049ec270ce6a48005576d24e97f8d2cb34d3de28507f7c3d"},
};

} // namespace

class TstRegelpruefsummen : public QObject
{
    Q_OBJECT

private slots:
    void mitgelieferteDateienUnveraendert()
    {
        const QDir d(QStringLiteral(TZ_REGELWERK_ORDNER));
        QStringList dateien = d.entryList({QStringLiteral("*.json")}, QDir::Files, QDir::Name);
        dateien.removeIf([](const QString &n) { return n.contains(QLatin1String("aufstieg")); });
        QStringList abweichungen, ist;
        for (const QString &name : dateien) {
            QFile f(d.filePath(name));
            QVERIFY(f.open(QIODevice::ReadOnly));
            Regelwerk r;
            QString fehler;
            QStringList warnungen;
            QVERIFY2(ladeRegelwerk(f.readAll(), r, &fehler, &warnungen), qPrintable(name + u'\n' + fehler));
            // Mitgelieferte Dateien laden ohne Warnung (kein unbekanntes Zusatzfeld).
            QVERIFY2(warnungen.isEmpty(), qPrintable(name + u'\n' + warnungen.join(u'\n')));
            ist << QStringLiteral("    {\"%1\", %2, \"%3\",\n     \"%4\"},")
                       .arg(name)
                       .arg(r.revision)
                       .arg(QString::fromStdString(r.pruefsumme), QString::fromStdString(r.pruefsummeRechengrundlage));
            const Festgenagelt *soll = nullptr;
            for (const auto &x : kFestgenagelt)
                if (name == QLatin1String(x.datei))
                    soll = &x;
            if (!soll) {
                abweichungen << QStringLiteral("%1: neue Datei, Prüfsumme nicht festgenagelt").arg(name);
                continue;
            }
            if (r.pruefsumme != soll->pruefsumme || r.revision != soll->revision)
                abweichungen << QStringLiteral("%1: Revision %2, Prüfsumme %3 (festgenagelt: Revision %4, %5)%6")
                                    .arg(name)
                                    .arg(r.revision)
                                    .arg(QString::fromStdString(r.pruefsumme))
                                    .arg(soll->revision)
                                    .arg(QLatin1String(soll->pruefsumme))
                                    .arg(r.pruefsummeRechengrundlage == soll->rechengrundlage
                                             ? QStringLiteral(" – Rechengrundlage unverändert, nur Texte geändert")
                                             : QString());
            else if (r.pruefsummeRechengrundlage != soll->rechengrundlage)
                abweichungen << QStringLiteral("%1: Rechengrundlage %2 (festgenagelt %3)")
                                    .arg(name, QString::fromStdString(r.pruefsummeRechengrundlage), QLatin1String(soll->rechengrundlage));
        }
        for (const auto &x : kFestgenagelt)
            if (!dateien.contains(QLatin1String(x.datei)))
                abweichungen << QStringLiteral("%1: festgenagelt, aber nicht mehr vorhanden (alte Revisionen bleiben im Programm)")
                                    .arg(QLatin1String(x.datei));
        QVERIFY2(abweichungen.isEmpty(),
                 qPrintable(QStringLiteral("Mitgelieferte Regeldatei geändert. Änderung nur als neue Revision "
                                           "(neue Datei, Feld „revision“), siehe Kopf dieses Tests.\n%1\n\nAktuelle Werte:\n%2")
                                .arg(abweichungen.join(u'\n'), ist.join(u'\n'))));
    }
};

QTEST_GUILESS_MAIN(TstRegelpruefsummen)
#include "tst_regelpruefsummen.moc"
