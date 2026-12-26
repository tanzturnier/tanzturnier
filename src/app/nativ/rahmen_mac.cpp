#include "nativrahmen.h"

#include <QGuiApplication>
#include <QCoreApplication>
#include <QJsonDocument>
#include <QMainWindow>
#include <QWidget>
#include <QWindow>

extern "C" {
using Rueckruf = void (*)(void *, const char *, const char *);
void *tz_rahmen_erzeuge(Rueckruf, void *);
void *tz_rahmen_ansicht(void *);
void tz_rahmen_stand(void *, const char *);
void tz_rahmen_aktionen(void *, const char *);
void tz_rahmen_fenster(void *, void *);
double tz_rahmen_rand(void *);
void tz_rahmen_frei(void *);
}

namespace tz {

namespace {

class RahmenMac final : public NativRahmen {
public:
    explicit RahmenMac(QMainWindow *fenster) : NativRahmen(fenster), m_fenster(fenster)
    {
        m_r = tz_rahmen_erzeuge(
            [](void *k, const char *art, const char *wert) {
                auto *ich = static_cast<RahmenMac *>(k);
                const QByteArray a(art);
                const QString w = QString::fromUtf8(wert);
                // Erst nach dem SwiftUI-Durchgang (Qt baut die Navigation neu) und nicht
                // aus der Dispatch-Schlange: Aktionen öffnen Dialoge mit eigener Schleife.
                QMetaObject::invokeMethod(ich, [ich, a, w] {
                    if (a == "gewaehlt")
                        emit ich->gewaehlt(w);
                    else if (a == "geoeffnet")
                        emit ich->geoeffnet(w);
                    else if (a == "klapp" || a == "filter") { // „id=wert“
                        const qsizetype i = w.lastIndexOf(QLatin1Char('='));
                        const int zahl = w.mid(i + 1).toInt();
                        if (a == "klapp")
                            emit ich->geklappt(w.left(i), zahl != 0);
                        else
                            emit ich->gefiltert(w.left(i), zahl);
                    } else if (a == "suche")
                        emit ich->gesucht(w);
                    else if (a == "aktion")
                        emit ich->aktion(w);
                }, Qt::QueuedConnection);
            },
            this);
        QWindow *fremd = QWindow::fromWinId(reinterpret_cast<WId>(tz_rahmen_ansicht(m_r)));
        m_leiste = QWidget::createWindowContainer(fremd, fenster);
        m_leiste->setMinimumWidth(200);
        m_leiste->setMaximumWidth(360);
    }
    // Der Rahmen lebt so lange wie das Hauptfenster, also bis zum Programmende;
    // tz_rahmen_frei erst hier, weil Qt die Ansicht bis dahin hält.
    ~RahmenMac() override { tz_rahmen_frei(m_r); }

    QWidget *seitenleiste() override { return m_leiste; }
    void setzeStand(const QJsonObject &stand) override
    {
        tz_rahmen_stand(m_r, QJsonDocument(stand).toJson(QJsonDocument::Compact).constData());
    }
    void zeigeAktionen(const QStringList &namen) override
    {
        tz_rahmen_aktionen(m_r, namen.join(QLatin1Char(',')).toUtf8().constData());
    }
    void richteFensterEin() override
    {
        tz_rahmen_fenster(m_r, reinterpret_cast<void *>(m_fenster->winId()));
    }
    int obererRand() const override
    {
        return qRound(tz_rahmen_rand(reinterpret_cast<void *>(m_fenster->winId())));
    }

private:
    QMainWindow *m_fenster;
    void *m_r = nullptr;
    QWidget *m_leiste = nullptr;
};

} // namespace

NativRahmen *NativRahmen::erzeuge(QMainWindow *fenster)
{
    if (QGuiApplication::platformName() != QLatin1String("cocoa")
        || QCoreApplication::arguments().contains(QStringLiteral("--selbsttest"))
        || qEnvironmentVariable("TANZTURNIER_OPTIK") == QLatin1String("qt"))
        return nullptr;
    return new RahmenMac(fenster);
}

} // namespace tz
