#include "verbindungsbefund.h" // ohne Ordner: lupdate fände den Namensraum sonst nicht

namespace tz {

namespace {
constexpr int kSchwach = 35;   // Prozent

void dazu(QList<Befund> &aus, Befund::Art art, const QString &text, const QString &rat = {}) { aus.append({art, text, rat}); }
}

QList<Befund> Verbindungsbefund::werteAus(const Verbindungslage &l)
{
    using A = Befund::Art;
    QList<Befund> aus;
    if (l.adressen.isEmpty()) {
        dazu(aus, A::Fehler, tr("Dieser Rechner ist mit keinem Netzwerk verbunden."),
             tr("Netzwerkkabel einstecken oder WLAN einschalten. Danach hier noch einmal prüfen."));
        return aus; // alles Weitere folgt daraus
    }
    eigenesNetz(aus, l);
    mehrplatz(aus, l);
    if (!l.port) {
        dazu(aus, A::Fehler, tr("Dieser Rechner nimmt keine Digis an: Der Webserver läuft nicht."),
             tr("Das Programm beenden und neu starten. Es darf nur einmal laufen."));
        return aus;
    }
    zugang(aus, l);
    const Digigruppen x = gruppiere(l.digis);
    if (l.digis.isEmpty())
        keineDigis(aus, l);
    else
        erreichbarkeit(aus, x);
    geraete(aus, x);
    return aus;
}

void Verbindungsbefund::eigenesNetz(QList<Befund> &aus, const Verbindungslage &l)
{
    using A = Befund::Art;
    dazu(aus, A::Gut, tr("Dieser Rechner ist im Netzwerk (%1).").arg(l.adressen.join(QStringLiteral(", "))));
    if (l.adressen.size() > 1)
        dazu(aus, A::Hinweis, tr("Dieser Rechner ist in mehreren Netzwerken gleichzeitig."),
             tr("Die Tablets müssen im selben Netzwerk sein. Im Zweifel das Netzwerk ausschalten, das nicht zum Turnier gehört, auch ein VPN."));
    if (l.nurFunk)
        dazu(aus, A::Hinweis, tr("Dieser Rechner hängt nur am WLAN."), tr("Mit einem Netzwerkkabel zum Router ist die Verbindung zuverlässiger."));
}

void Verbindungsbefund::mehrplatz(QList<Befund> &aus, const Verbindungslage &l)
{
    using A = Befund::Art;
    if (l.arbeitsplatz) {
        const QString name = l.hauptrechner.isEmpty() ? tr("dem Hauptrechner") : l.hauptrechner;
        if (l.hauptrechnerVerbunden)
            dazu(aus, A::Gut, tr("Die Verbindung zu %1 steht.").arg(name));
        else
            dazu(aus, A::Fehler, tr("Keine Verbindung zu %1.").arg(name),
                 tr("Prüfen, ob der Hauptrechner läuft und die Veranstaltung dort offen ist. Dann Netzwerkkabel und WLAN an beiden Rechnern "
                    "prüfen. Dieser Rechner verbindet sich von selbst wieder."));
    } else if (l.arbeitsplaetze > 0) {
        dazu(aus, A::Gut, tr("Verbundene Arbeitsplätze: %1.").arg(l.arbeitsplaetze));
    }
    if (!l.konflikt.isEmpty())
        dazu(aus, A::Fehler, l.konflikt, tr("Die Turnierleitung legt fest, welcher Rechner Hauptrechner ist (Menü „Netzwerk“)."));
}

void Verbindungsbefund::zugang(QList<Befund> &aus, const Verbindungslage &l)
{
    using A = Befund::Art;
    if (!l.selbstErreichbar)
        dazu(aus, A::Fehler, tr("Dieser Rechner ist über seine Netzwerkadresse nicht erreichbar."),
             tr("Wahrscheinlich blockiert ihn die Firewall oder ein Virenschutz. Tanzturnier dort zulassen."));
    if (!l.appZugang && l.kennungBeschaedigt)
        dazu(aus, A::Fehler, tr("Der Zugang für die Digi-App ist nicht offen: Die Netzkennung dieses Rechners ist beschädigt."),
             tr("Neu starten allein hilft nicht. Das Programm beenden, im Ordner „%1“ die Dateien „netz-schluessel.pem“ und "
                "„netz-zertifikat.pem“ umbenennen und wieder starten. Es legt dann neue an. Arbeitsplätze, die diesen Rechner "
                "schon kennen, fragen einmal, ob sie ihm noch vertrauen sollen, und Digis unter Umständen noch einmal nach der PIN.")
                 .arg(l.kennungOrdner.isEmpty() ? tr("Programmdaten") : l.kennungOrdner));
    else if (!l.appZugang)
        dazu(aus, A::Hinweis, tr("Der Zugang für die Digi-App ist nicht offen."),
             tr("Das Programm neu starten. Bis dahin geht das Werten nur im Browser."));
}

Verbindungsbefund::Digigruppen Verbindungsbefund::gruppiere(const QList<Digilage> &digis)
{
    Digigruppen x;
    for (const Digilage &d : digis) {
        if (d.verbunden)
            x.da << d.name;
        else
            x.weg << (d.sekunden < 0 ? tr("%1 (noch nie gemeldet)").arg(d.name)
                    : d.sekunden < 90 ? tr("%1 (seit %2 Sekunden)").arg(d.name).arg(d.sekunden)
                                      : tr("%1 (seit %2 Minuten)").arg(d.name).arg(d.sekunden / 60));
        if (d.verbunden && d.signal >= 0 && d.signal < kSchwach)
            x.schwach << tr("%1 (%2 %)").arg(d.name).arg(d.signal);
        if (akkuFastLeer(d.akku, d.laedt))
            x.leer << tr("%1 (%2 %)").arg(d.name).arg(d.akku);
        if (d.verbunden && !d.wlan.isEmpty() && !x.netze.contains(d.wlan))
            x.netze << d.wlan;
    }
    return x;
}

void Verbindungsbefund::keineDigis(QList<Befund> &aus, const Verbindungslage &l)
{
    using A = Befund::Art;
    if (l.selbstErreichbar)
        dazu(aus, A::Hinweis, tr("Bisher hat sich kein Digi gemeldet."),
             (l.windows ? tr("Die Windows-Firewall fragt beim ersten Start, ob Tanzturnier im Netzwerk erreichbar sein darf. Wurde das "
                             "abgelehnt, erscheint kein Digi. ")
                        : QString())
                 + tr("Prüfen, ob die Tablets im selben WLAN sind wie dieser Rechner. Ein Gäste-WLAN trennt die Geräte oft voneinander."));
    else if (l.wertungLaeuft)
        dazu(aus, A::Fehler, tr("Kein Digi ist verbunden."), tr("Zuerst das Problem darüber lösen."));
}

void Verbindungsbefund::erreichbarkeit(QList<Befund> &aus, const Digigruppen &x)
{
    using A = Befund::Art;
    if (!x.da.isEmpty())
        dazu(aus, A::Gut, tr("Verbunden: %1.").arg(x.da.join(QStringLiteral(", "))));
    if (!x.weg.isEmpty() && x.da.isEmpty())
        dazu(aus, A::Fehler, tr("Kein Digi ist erreichbar: %1.").arg(x.weg.join(QStringLiteral(", "))),
             tr("Wenn alle gleichzeitig weg sind, liegt es am WLAN oder an diesem Rechner, nicht an den Tablets. Router prüfen, dann das "
                "Netzwerkkabel. Eingaben bleiben auf den Tablets gespeichert."));
    else if (!x.weg.isEmpty())
        dazu(aus, A::Fehler, tr("Nicht erreichbar: %1. Die anderen sind verbunden.").arg(x.weg.join(QStringLiteral(", "))),
             tr("Das liegt am Gerät: Bildschirm einschalten, Digi-App öffnen, WLAN am Gerät prüfen, näher an den Router gehen. Eingaben "
                "bleiben auf dem Gerät gespeichert."));
}

void Verbindungsbefund::geraete(QList<Befund> &aus, const Digigruppen &x)
{
    using A = Befund::Art;
    if (x.netze.size() > 1)
        dazu(aus, A::Hinweis, tr("Die Digis sind in verschiedenen WLANs: %1.").arg(x.netze.join(QStringLiteral(", "))),
             tr("Am besten alle in dasselbe WLAN bringen."));
    if (!x.schwach.isEmpty())
        dazu(aus, A::Hinweis, tr("Schwaches WLAN: %1.").arg(x.schwach.join(QStringLiteral(", "))), tr("Router näher an die Fläche oder höher stellen."));
    if (!x.leer.isEmpty())
        dazu(aus, A::Hinweis, tr("Akku fast leer: %1.").arg(x.leer.join(QStringLiteral(", "))), tr("Gerät laden oder ein Ersatzgerät bereitlegen."));
}

Verbindungslage Verbindungsbefund::ohneNamen(const Verbindungslage &l)
{
    // Feld für Feld übernommen: Ein neues Feld bleibt leer, bis es hier steht.
    Verbindungslage o;
    for (qsizetype i = 0; i < l.adressen.size(); ++i)
        o.adressen << tr("Adresse %1").arg(i + 1);
    o.nurFunk = l.nurFunk;
    o.port = l.port;
    o.selbstErreichbar = l.selbstErreichbar;
    o.appZugang = l.appZugang;
    o.kennungBeschaedigt = l.kennungBeschaedigt; // ohne Ordner: Darin steht der Benutzername
    o.browserweg = l.browserweg;
    o.wertungLaeuft = l.wertungLaeuft;
    o.windows = l.windows;
    o.arbeitsplatz = l.arbeitsplatz;
    o.hauptrechnerVerbunden = l.hauptrechnerVerbunden;
    o.arbeitsplaetze = l.arbeitsplaetze;
    QStringList netze;
    for (qsizetype i = 0; i < l.digis.size(); ++i) {
        const Digilage &d = l.digis[i];
        Digilage x;
        x.name = tr("Digi %1").arg(i + 1);
        x.verbunden = d.verbunden;
        x.sekunden = d.sekunden;
        x.signal = d.signal;
        x.akku = d.akku;
        x.laedt = d.laedt;
        if (!d.wlan.isEmpty()) {
            if (!netze.contains(d.wlan))
                netze << d.wlan;
            x.wlan = tr("WLAN %1").arg(netze.indexOf(d.wlan) + 1);
        }
        o.digis << x;
    }
    if (!l.konflikt.isEmpty())
        o.konflikt = tr("Ein weiterer Rechner tritt als Hauptrechner derselben Veranstaltung auf.");
    return o;
}

QString Verbindungsbefund::alsText(const QList<Befund> &b)
{
    QString s;
    for (const Befund &x : b) {
        s += (x.art == Befund::Art::Gut ? QStringLiteral("[gut] ") : x.art == Befund::Art::Hinweis ? QStringLiteral("[Hinweis] ") : QStringLiteral("[FEHLER] "))
             + x.text + QLatin1Char('\n');
        if (!x.rat.isEmpty())
            s += QStringLiteral("    → ") + x.rat + QLatin1Char('\n');
    }
    return s;
}

} // namespace tz
