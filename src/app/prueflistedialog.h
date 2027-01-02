// Prüfliste der nicht übertragenen Eingaben (Mehrplatz, 2026-12-21): Fenster, Anzahl offener Einträge und das Nachtragen
// gesicherter Check-ins und Startgeldbuchungen. Eine je NetzAnbindung (netzdialoge.h); gelesen und verglichen wird in pruefliste.h.
#pragma once

#include <QCoreApplication>
#include <QDialog>
#include <QObject>
#include <QPointer>

#include <functional>

namespace tz {

class Hauptfenster;
class Netzbetrieb;
struct GesicherteEingabe;

class Netzpruefliste final : public QObject {
    Q_DECLARE_TR_FUNCTIONS(tz::NetzAnbindung)
public:
    struct Zugang {
        Hauptfenster *fenster;
        std::function<Netzbetrieb *()> vorhanden; // kann leer sein
        std::function<Netzbetrieb *()> betrieb;   // legt ihn bei Bedarf an
        std::function<bool(const QString &titel, const QString &text)> frage;
        std::function<void(const QString &titel, const QString &text)> melde;
    };
    Netzpruefliste(Zugang z, QObject *eltern);

    void zeige();
    QDialog *fenster() const;
    int anzahl();

private:
    void uebernehmeCheckins(const GesicherteEingabe &e);
    void uebernehmeZahlungen(const GesicherteEingabe &e);

    Zugang m_z;
    QPointer<QDialog> m_dlg;
    bool m_wartet = false; // auf die Sperre eines Bereichs
};

} // namespace tz
