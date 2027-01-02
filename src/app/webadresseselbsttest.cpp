#include "webadresseselbsttest.h"

#include "hauptfenster.h"

#include <QDesktopServices>
#include <QPixmap>
#include <QPushButton>
#include <QUrl>

namespace tz {

namespace {

// Nimmt die Adresse statt des Browsers entgegen.
class Browserersatz : public QObject {
    Q_OBJECT
public:
    Browserersatz() { QDesktopServices::setUrlHandler(QStringLiteral("http"), this, "oeffne"); }
    ~Browserersatz() override { QDesktopServices::unsetUrlHandler(QStringLiteral("http")); }
    QList<QUrl> geoeffnet;

public slots:
    void oeffne(const QUrl &url) { geoeffnet << url; }
};

} // namespace

void webadresseTest(Hauptfenster &f, const QString &bildPfad, const std::function<void(bool, const QString &)> &pruefe)
{
    Browserersatz browser;
    auto *knopf = f.findChild<QPushButton *>(QStringLiteral("webserveradresse"));
    pruefe(knopf && knopf->isEnabled(), QStringLiteral("Webserver: Adresse in der Statuszeile ist ein Knopf"));
    if (!knopf)
        return;
    if (!bildPfad.isEmpty())
        f.grab().save(bildPfad);
    knopf->click();
    const QUrl url = browser.geoeffnet.value(0);
    pruefe(browser.geoeffnet.size() == 1 && url.port() > 0 && knopf->text().contains(url.toString()),
           QStringLiteral("Webserver: Klick öffnet die angezeigte Adresse im Browser (%1)").arg(url.toString()));
}

} // namespace tz

#include "webadresseselbsttest.moc"
