// Selbsttest HeatDraw: ein laufendes Testturnier über Menü und Dialog einschalten, vollständig beim Nachbau des
// Servers ankommen lassen, Netzausfall, Ausschalten. Nie gegen den echten Dienst.
#include "demoturnier.h"
#include "hauptfenster.h"
#include "heatdraw/heatdrawattrappe.h"
#include "heatdrawausgabe.h"
#include "heatdrawdialog.h"
#include "kern/zeitplan.h"
#include "messlauf.h"
#include "ordner.h"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QElapsedTimer>
#include <QLabel>
#include <QPushButton>
#include <QSettings>
#include <QTimeZone>

#include <algorithm>

namespace tz {

namespace {

bool bis(const std::function<bool()> &fertig, int ms = 15000)
{
    QElapsedTimer uhr;
    uhr.start();
    while (!fertig() && uhr.elapsed() < ms) {
        QEventLoop schleife;
        QTimer::singleShot(20, &schleife, &QEventLoop::quit);
        schleife.exec();
    }
    return fertig();
}

QString ersteAblehnung(const HeatdrawAttrappe &server)
{
    for (const auto &a : server.anfragen)
        if (a.status >= 400)
            return QStringLiteral("%1 %2: %3 %4").arg(a.methode, a.pfad).arg(a.status).arg(a.code);
    return {};
}

// Ein freier Block auf eigener Fläche: lässt sich unabhängig vom Stand des Testturniers starten.
int fuegeBlockAn(Veranstaltung &v, const std::string &tag)
{
    Flaeche f;
    f.id = 1;
    for (const Flaeche &x : v.flaechen)
        f.id = std::max(f.id, x.id + 1);
    f.kuerzel = "Probe";
    v.flaechen.push_back(f);
    Zeitplanposition p;
    p.art = Positionsart::FreierBlock;
    p.titel = "Stellprobe";
    p.dauer = 1800;
    zeitplantag(v.zeitplan, tag, f.id).beginn = QTime::currentTime().toString(QStringLiteral("HH:mm")).toStdString();
    fuegePositionEin(v, p, tag, f.id, 0);
    veroeffentlicheZeitplan(v, tag + "T00:00:00");
    for (const Zeitplantag &t : v.zeitplan.tage)
        if (t.flaecheId == f.id && !t.positionen.empty())
            return t.positionen.front().id;
    return 0;
}

// Bedient den Dialog hinter dem Menüeintrag „HeatDraw …“.
bool imDialog(Hauptfenster &f, const std::function<void(HeatdrawDialog &)> &tu)
{
    bool da = false;
    QTimer::singleShot(0, &f, [&] {
        if (auto *d = qobject_cast<HeatdrawDialog *>(QApplication::activeModalWidget())) {
            da = true;
            tu(*d);
            if (d->isVisible())
                d->accept();
        }
    });
    for (QAction *a : f.findChildren<QAction *>())
        if (a->text().contains(QStringLiteral("HeatDraw")))
            a->trigger();
    return da;
}

} // namespace

void heatdrawSelbsttest(Hauptfenster &f, const QString &bildPfad, const std::function<void(bool, const QString &)> &pruefe)
{
    HeatdrawAttrappe server;
    HeatdrawAusgabe &h = *f.heatdraw();
    const bool horcht = server.oeffne();
    server.heute = QDate::currentDate();
    h.sender().setzeZugang({server.adresse(), {}}); // vor allem anderen: nie der echte Dienst
    h.sender().setzeAbstaende({50, 200, 20, 50, 2000});
    h.setzeRuhe(20);

    Veranstaltung demo = laufendeDemoVeranstaltung(QDateTime(QDate::currentDate(), QTime(14, 0)));
    demo.kennung = ordner::neueVeranstaltungskennung().toStdString();
    const int block = fuegeBlockAn(demo, QDate::currentDate().toString(Qt::ISODate).toStdString());
    f.setzeVeranstaltung(demo);
    const Veranstaltung &v = f.veranstaltung();
    const auto *status = f.findChild<QLabel *>(QStringLiteral("heatdrawstatus"));

    bool gesperrt = false;
    const bool sichtbar = imDialog(f, [&](HeatdrawDialog &d) {
        gesperrt = !d.schalter()->isEnabled() && !d.pruefKnopf()->isEnabled() && d.stand()->text().contains(QStringLiteral("keinen Zugang"));
    });
    pruefe(horcht && sichtbar && gesperrt && server.anfragen.empty() && status->isHidden(),
           QStringLiteral("HeatDraw: ohne Token sichtbar, erklärt und nicht einschaltbar"));

    h.sender().setzeZugang({server.adresse(), server.token()});
    imDialog(f, [&](HeatdrawDialog &d) {
        d.schalter()->setChecked(true);
        if (!bildPfad.isEmpty())
            d.grab().save(bildPfad);
    });
    using Stand = HeatdrawSender::Stand;
    const auto aktuell = [&] { return h.sender().stand() == Stand::Aktuell; };
    const bool angekommen = bis(aktuell);
    const QString zone = QString::fromLatin1(QTimeZone::systemTimeZoneId());
    const HeatdrawSatz soll = heatdrawDokumente(v, {QDateTime::currentDateTime().toString(Qt::ISODate).left(19), zone});
    QMap<QString, int> arten;
    for (const QString &p : server.pfade())
        ++arten[p.section(u'/', -2, -2).isEmpty() ? p.section(u'/', -1) : p.contains(QStringLiteral("/rounds/")) ? QStringLiteral("rounds") : p.section(u'/', 1, 1)];
    pruefe(angekommen && !soll.dokumente.empty() && server.pfade().size() == int(soll.dokumente.size()) && ersteAblehnung(server).isEmpty(),
           QStringLiteral("HeatDraw: laufendes Testturnier vollständig und gültig angekommen, %1 von %2 Dokumenten %3 %4")
               .arg(server.pfade().size()).arg(soll.dokumente.size()).arg(ersteAblehnung(server), h.sender().text()));
    pruefe(!status->isHidden() && status->text().contains(u':'), QStringLiteral("HeatDraw: Statuszeile zeigt den letzten Versand (%1)").arg(status->text()));

    // Netz weg: Das Turnier läuft weiter, danach kommt der neueste Stand.
    const quint16 port = server.port();
    server.schliesse();
    const QString hindernis = f.server().starteBlock(block, false);
    const bool laeuft = istzeitDerPosition(v, block) && !istzeitDerPosition(v, block)->start.empty();
    const bool gemeldet = bis([&] { return h.sender().stand() == Stand::Fehler || h.sender().stand() == Stand::Wartet; });
    const std::size_t vorher = server.anfragen.size();
    const bool wieder = server.oeffne(port);
    const bool nachgeliefert = bis([&] { return aktuell() && server.anfragen.size() > vorher; });
    pruefe(block > 0 && laeuft && gemeldet && wieder && nachgeliefert && ersteAblehnung(server).isEmpty(),
           QStringLiteral("HeatDraw: ohne Netz läuft der Block weiter, danach wird nachgeliefert (Block %1, läuft %2, gemeldet %3, offen %4, nachgeliefert %5) %6")
               .arg(block).arg(laeuft).arg(gemeldet).arg(wieder).arg(nachgeliefert).arg(hindernis + ersteAblehnung(server)));

    imDialog(f, [](HeatdrawDialog &d) { d.schalter()->setChecked(false); });
    const std::size_t ende = server.anfragen.size();
    f.server().starteBlock(block, true);
    bis([] { return false; }, 200);
    pruefe(server.anfragen.size() == ende && status->isHidden() && !v.heatdraw.an, QStringLiteral("HeatDraw: ausgeschaltet geht nichts mehr hinaus"));

    // Die Abbildung läuft im Thread der Oberfläche: Auch eine große Veranstaltung darf sie nicht anhalten.
    const Veranstaltung gross = messVeranstaltung();
    QElapsedTimer uhr;
    uhr.start();
    const std::size_t n = heatdrawDokumente(gross, {QStringLiteral("2027-03-13T10:00:00"), zone}).dokumente.size();
    pruefe(uhr.elapsed() < 1000, QStringLiteral("HeatDraw: große Veranstaltung (%1 Turniere, %2 Dokumente) in %3 ms abgebildet")
                                     .arg(gross.turniere.size()).arg(n).arg(uhr.elapsed()));
    h.sender().setzeZugang({server.adresse(), {}});
}

} // namespace tz
