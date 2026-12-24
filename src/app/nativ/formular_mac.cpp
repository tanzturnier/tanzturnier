#include "nativformular.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QWidget>
#include <QWindow>

extern "C" {
using Rueckruf = void (*)(void *, const char *, const char *);
void *tz_formular_erzeuge(Rueckruf, void *);
void *tz_formular_ansicht(void *);
void tz_formular_inhalt(void *, const char *);
void tz_formular_verarbeitet(void *, const char *);
bool tz_formular_probe(void *, const char *);
void tz_formular_frei(void *);
}

namespace tz {

namespace {

class FormularMac final : public NativFormular {
public:
    explicit FormularMac(QWidget *eltern) : NativFormular(eltern)
    {
        m_f = tz_formular_erzeuge(
            [](void *k, const char *art, const char *wert) {
                auto *ich = static_cast<FormularMac *>(k);
                const QString a = QString::fromUtf8(art);
                const QString id = a.section(QLatin1Char(':'), 1);
                const QString w = QString::fromUtf8(wert);
                // Erst nach dem SwiftUI-Durchgang und nicht aus der Dispatch-Schlange:
                // Die Bearbeitung darf Rückfragen mit eigener Ereignisschleife öffnen.
                QMetaObject::invokeMethod(ich, [ich, a, id, w] {
                    if (a.startsWith(QLatin1String("geaendert:"))) {
                        tz_formular_verarbeitet(ich->m_f, id.toUtf8().constData());
                        emit ich->geaendert(id, w);
                    } else if (a.startsWith(QLatin1String("betreten:"))) {
                        emit ich->betreten(id);
                    } else if (a.startsWith(QLatin1String("verlassen:"))) {
                        emit ich->verlassen(id);
                    } else {
                        emit ich->gedrueckt(id);
                    }
                }, Qt::QueuedConnection);
            },
            this);
        m_ansicht = QWidget::createWindowContainer(
            QWindow::fromWinId(reinterpret_cast<WId>(tz_formular_ansicht(m_f))), eltern);
    }
    ~FormularMac() override { tz_formular_frei(m_f); }

    QWidget *ansicht() override { return m_ansicht; }
    void setzeInhalt(const QJsonObject &inhalt) override
    {
        tz_formular_inhalt(m_f, QJsonDocument(inhalt).toJson(QJsonDocument::Compact).constData());
    }
    bool probeTippen(const QString &text) override { return tz_formular_probe(m_f, text.toUtf8().constData()); }

private:
    void *m_f = nullptr;
    QWidget *m_ansicht = nullptr;
};

} // namespace

NativFormular *NativFormular::erzeuge(QWidget *eltern)
{
    if (QGuiApplication::platformName() != QLatin1String("cocoa")
        || QCoreApplication::arguments().contains(QStringLiteral("--selbsttest"))
        || qEnvironmentVariable("TANZTURNIER_OPTIK") == QLatin1String("qt"))
        return nullptr;
    return new FormularMac(eltern);
}

} // namespace tz
