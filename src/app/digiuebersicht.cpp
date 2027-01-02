#include "digiuebersicht.h"

#include "anzeigenamen.h"
#include "systemfarben.h"
#include "systemmeldung.h"
#include "server/webserver.h"

#include <QCoreApplication>
#include <QDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QJsonArray>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

namespace tz {
namespace {

constexpr auto kName = "digiUebersicht";

QString ich()
{
    return qEnvironmentVariable("USER", qEnvironmentVariable("USERNAME"));
}

class DigiUebersicht : public QDialog {
    Q_DECLARE_TR_FUNCTIONS(tz::DigiUebersicht)
public:
    DigiUebersicht(Webserver &server, QWidget *eltern) : QDialog(eltern), m_server(server)
    {
        setObjectName(QLatin1String(kName));
        setAttribute(Qt::WA_DeleteOnClose);
        setWindowTitle(tr("Digis im Netz"));
        resize(980, 480);
        auto *l = new QVBoxLayout(this);
        auto *text = new QLabel(tr("Geräte mit der Digi-App melden sich von selbst, sobald sie im selben Netz sind. Ein fest gebundenes Digi "
                                   "zeigt nur Turniere dieses Rechners. Ist es einem Wertungsrichter zugeordnet, steht sein Name auf dem "
                                   "Digi, und er wertet ohne PIN."));
        text->setWordWrap(true);
        l->addWidget(text);
        m_adresse = new QLabel;
        m_adresse->setObjectName(QStringLiteral("digiAppAdresse"));
        m_adresse->setTextInteractionFlags(Qt::TextSelectableByMouse);
        m_adresse->setWordWrap(true);
        l->addWidget(m_adresse);

        m_liste = new QTableWidget(0, 8);
        m_liste->setObjectName(QStringLiteral("digiListe"));
        m_liste->setHorizontalHeaderLabels({tr("Digi"), tr("Name"), tr("Zustand"), tr("Fest gebunden"), tr("Wertungsrichter"), tr("Akku"),
                                            tr("WLAN"), tr("Adresse")});
        m_liste->verticalHeader()->hide();
        m_liste->setEditTriggers(QAbstractItemView::NoEditTriggers);
        m_liste->setSelectionBehavior(QAbstractItemView::SelectRows);
        m_liste->setSelectionMode(QAbstractItemView::SingleSelection);
        m_liste->horizontalHeader()->setStretchLastSection(true);
        l->addWidget(m_liste, 1);

        auto *knoepfe = new QHBoxLayout;
        const auto knopf = [&](const QString &beschriftung, const char *objekt) {
            auto *b = new QPushButton(beschriftung);
            b->setObjectName(QLatin1String(objekt));
            b->setAutoDefault(false);
            knoepfe->addWidget(b);
            return b;
        };
        m_name = knopf(tr("Name …"), "digiName");
        m_name->setToolTip(tr("Kurzer Name wie „Tablet 3“. Er steht auch auf dem Digi und gilt bei allen Rechnern."));
        m_binden = knopf(tr("Fest binden"), "digiBinden");
        m_wr = knopf(tr("Wertungsrichter zuordnen …"), "digiWr");
        knoepfe->addStretch();
        auto *zu = knopf(tr("Schließen"), "digiZu");
        l->addLayout(knoepfe);

        connect(m_name, &QPushButton::clicked, this, [this] {
            const DigiGeraet g = gewaehlt();
            bool ok = false;
            const QString n = QInputDialog::getText(this, windowTitle(), tr("Name für Digi %1:").arg(g.digi), QLineEdit::Normal, g.name, &ok);
            if (ok)
                m_server.verbindungen().benenne(g.geraet, n, ich());
        });
        connect(m_binden, &QPushButton::clicked, this, [this] {
            const DigiGeraet g = gewaehlt();
            if (g.fest)
                m_server.verbindungen().loese(g.geraet, ich());
            else
                melde(m_server.verbindungen().binde(g.geraet, ich()));
        });
        connect(m_wr, &QPushButton::clicked, this, &DigiUebersicht::ordneZu);
        connect(zu, &QPushButton::clicked, this, &QDialog::close);
        connect(m_liste, &QTableWidget::itemSelectionChanged, this, [this] { zeigeKnoepfe(); });
        // Gebündelt: Viele Digis melden sich gern gleichzeitig.
        m_takt.setSingleShot(true);
        m_takt.setInterval(100);
        connect(&m_takt, &QTimer::timeout, this, [this] { fuelle(); });
        connect(&m_server.verbindungen(), &DigiVerbindungen::geaendert, this, [this] {
            if (!m_takt.isActive())
                m_takt.start();
        });
        auto *sekunden = new QTimer(this);
        connect(sekunden, &QTimer::timeout, this, [this] { fuelle(); });
        sekunden->start(2000);
        fuelle();
        m_liste->resizeColumnsToContents();
    }

private:
    void melde(const QString &grund)
    {
        if (!grund.isEmpty())
            Systemmeldung::warning(this, windowTitle(), kernText(grund));
    }

    DigiGeraet gewaehlt() const
    {
        const auto *i = m_liste->item(m_liste->currentRow(), 0);
        const QString geraet = i && !m_liste->selectedItems().isEmpty() ? i->data(Qt::UserRole).toString() : QString();
        for (const DigiGeraet &g : m_digis)
            if (g.geraet == geraet)
                return g;
        return {};
    }

    void ordneZu()
    {
        const DigiGeraet g = gewaehlt();
        QStringList namen;
        QList<int> ids;
        int jetzt = 0;
        for (const QJsonValue &w : m_server.digi().pinListe()) {
            const QJsonObject o = w.toObject();
            if (o["id"].toInt() == g.wertungsrichterId)
                jetzt = static_cast<int>(ids.size());
            ids << o["id"].toInt();
            namen << wrText(o);
        }
        if (namen.isEmpty()) {
            melde(tr("Die Veranstaltung hat noch keine Wertungsrichter."));
            return;
        }
        bool ok = false;
        const QString n = QInputDialog::getItem(this, windowTitle(), tr("Digi %1 fest zuordnen:").arg(g.name.isEmpty() ? g.digi : g.name), namen,
                                                jetzt, false, &ok);
        if (ok)
            melde(m_server.verbindungen().ordneZu(g.geraet, ids.value(namen.indexOf(n)), ich()));
    }

    static QString wrText(const QJsonObject &o) { return o["kennung"].toString() + QStringLiteral(" – ") + o["name"].toString(); }

    static QString zustand(const DigiGeraet &g)
    {
        if (!g.wertetBei.isEmpty())
            return tr("wertet bei %1").arg(g.wertetBei);
        if (g.sekunden < 0)
            return tr("noch nicht gemeldet");
        if (!g.verbunden)
            return g.sekunden < 120 ? tr("getrennt seit %1 s").arg(g.sekunden) : tr("getrennt seit %1 min").arg(g.sekunden / 60);
        return g.wertet ? tr("wertet") : tr("bereit");
    }

    void zeigeKnoepfe()
    {
        const DigiGeraet g = gewaehlt();
        const bool da = !g.geraet.isEmpty();
        m_name->setEnabled(da);
        m_binden->setText(g.fest ? tr("Bindung lösen") : tr("Fest binden"));
        m_binden->setEnabled(da && (g.fest || g.gehoert.isEmpty()));
        m_wr->setEnabled(da && g.gehoert.isEmpty());
        const QString grund = g.gehoert.isEmpty() ? QString() : tr("Fest zugeordnet bei %1. Lösen geht nur dort oder am Digi selbst.").arg(g.gehoert);
        m_binden->setToolTip(grund);
        m_wr->setToolTip(grund);
    }

    void zeigeAdresse()
    {
        const quint16 port = m_server.appPort();
        const QStringList adressen = digiAdressen(port);
        m_adresse->setText(!port ? (m_server.browserwertung() ? tr("Die Digi-App ist gerade nicht erreichbar. Werten im Browser geht weiter.")
                                                              : tr("Die Digi-App ist gerade nicht erreichbar, und Werten im Browser ist ausgeschaltet."))
                                 : tr("Findet ein Digi diesen Rechner nicht, im Menü der Turnierleitung am Digi eintragen: %1")
                                       .arg(adressen.isEmpty() ? QString::number(port) : QUrl(adressen.first()).authority()));
        setzeTextrolle(m_adresse, port ? Farbrolle::Keine : Farbrolle::Fehler);
    }

    static QStringList zeile(const DigiGeraet &g, const QString &wertungsrichter)
    {
        return {g.digi, g.name, zustand(g),
                g.fest ? tr("an diesen Rechner") : g.gehoert.isEmpty() ? QString() : tr("bei %1").arg(g.gehoert),
                wertungsrichter,
                g.akku < 0 ? QStringLiteral("–") : (g.laedt ? tr("%1 %, lädt") : tr("%1 %")).arg(g.akku),
                QStringLiteral("%1 %2").arg(g.wlan.isEmpty() ? QStringLiteral("–") : g.wlan, g.signal < 0 ? QString() : tr("(%1 %)").arg(g.signal)).trimmed(),
                g.ip};
    }

    void fuelle()
    {
        zeigeAdresse();
        QHash<int, QString> wr;
        for (const QJsonValue &w : m_server.digi().pinListe())
            wr.insert(w.toObject()["id"].toInt(), wrText(w.toObject()));

        const QString vorher = gewaehlt().geraet;
        const QSignalBlocker still(m_liste);
        m_digis = m_server.verbindungen().digis();
        m_liste->setRowCount(static_cast<int>(m_digis.size()));
        m_liste->clearSelection();
        for (int z = 0; z < m_digis.size(); ++z) {
            const DigiGeraet &g = m_digis[z];
            const QStringList zellen = zeile(g, wr.value(g.wertungsrichterId));
            for (int sp = 0; sp < zellen.size(); ++sp) {
                auto *i = m_liste->item(z, sp);
                if (!i)
                    m_liste->setItem(z, sp, i = new QTableWidgetItem);
                i->setText(zellen[sp]);
                i->setToolTip(g.system.isEmpty() ? QString() : tr("%1, App %2").arg(g.system, g.app));
            }
            m_liste->item(z, 0)->setData(Qt::UserRole, g.geraet);
            if (g.geraet == vorher)
                m_liste->selectRow(z);
        }
        zeigeKnoepfe();
    }

    Webserver &m_server;
    QList<DigiGeraet> m_digis;
    QLabel *m_adresse;
    QTableWidget *m_liste;
    QPushButton *m_name, *m_binden, *m_wr;
    QTimer m_takt;
};

} // namespace

void zeigeDigiUebersicht(Webserver &server, QWidget *eltern)
{
    if (auto *offen = eltern->findChild<QDialog *>(QLatin1String(kName))) {
        offen->raise();
        offen->activateWindow();
        return;
    }
    (new DigiUebersicht(server, eltern))->show();
}

} // namespace tz
