// Wer darf mit welchem Gerät werten: PINs, QR-Codes, Sitzungen und feste Zuordnungen der Digis, samt Bremse gegen
// Ausprobieren. Kennt weder Bögen noch Netz; Protokoll, Ablage und Signale laufen über den DigiDienst (Umgebung).
#pragma once

#include "server/digidaten.h"

#include <QHash>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QString>

#include <functional>
#include <optional>

namespace tz {

// Zufällige Kennung aus dem Systemzufall, ohne leicht verwechselbare Zeichen
// (für Tokens und Sitzungen; auch vom Zugang der Turnierleitung genutzt).
QString zufallsKennung(int zeichen);

struct DigiSitzung {
    QString token;
    int wertungsrichterId = 0;
    QString geraet;
    QString adresse;
    qint64 letzterKontakt = 0;
    int akku = -1;  // Prozent, -1 = unbekannt
    int laedt = -1; // 1/0, -1 = unbekannt
    bool verbunden = true;
};

// Gerät mit der Digi-App, das hier gebunden oder benannt ist.
struct GebundenesDigi {
    QString digi;
    QString name;      // „Tablet 3“, leer = ohne
    bool fest = false; // fest an diesen Rechner gebunden
};

class DigiZugang {
public:
    struct Umgebung {
        std::function<qint64()> jetzt; // ms seit Epoche
        std::function<void(const QString &art, const QString &text, const QJsonObject &daten)> protokolliere;
        std::function<void(bool sofort)> geaendert; // Ablage nachziehen
        std::function<void()> statusGeaendert;
    };
    DigiZugang(const DigiStand &stand, Umgebung umgebung);

    void leere();
    // Felder der Ablage, die der Zugang selbst führt (pins, tokens, sitzungen, verdraengt, beendet, bindungen, digis, rechner).
    void schreibe(QJsonObject &o) const;
    void lade(const QJsonObject &o);
    // Siehe DigiDienst::setzeRechnerkennung.
    void setzeRechnerkennung(const QString &k);
    void pruefeDigiHerkunft();

    // --- PINs und QR-Codes ---
    void ergaenzePins();
    void erzeugePins();
    bool erneuerePin(int wertungsrichterId, const QString &wer);
    QString pin(int wertungsrichterId) const { return m_pins.value(wertungsrichterId); }
    const QHash<int, QString> &pins() const { return m_pins; }
    QString anmeldeToken(int wertungsrichterId);
    QJsonArray pinListe() const;

    // --- Digi-App ---
    QJsonObject fragePin(const QString &pin, const QString &geraet, const QHostAddress &von);
    QJsonObject werteOhnePin(const QString &geraet);
    void vergissScheine() { m_scheine.clear(); }
    QJsonObject digiStand(const QString &geraet) const;
    void digiZurueck(const QString &geraet);
    const QHash<QString, GebundenesDigi> &digis() const { return m_digis; }
    bool digiFest(const QString &geraet) const { return m_digis.value(geraet).fest; }
    int digiWertungsrichter(const QString &geraet) const; // 0 = keiner
    void bindeDigi(const QString &geraet, const QString &digi, const QString &wer);
    bool ordneDigiZu(const QString &geraet, const QString &digi, int wertungsrichterId, const QString &wer);
    bool loeseDigi(const QString &geraet, const QString &grund);
    void benenneDigi(const QString &geraet, const QString &digi, const QString &name, const QString &wer);

    // --- Bindung eines Wertungsrichters an sein Gerät ---
    bool gebunden(int wertungsrichterId) const { return m_bindungen.contains(wertungsrichterId); }
    QString geraetename(int wertungsrichterId) const { return m_bindungen.value(wertungsrichterId).name; }
    bool bindeGeraet(int wertungsrichterId, const QString &name, const QString &wer, QString *fehler);
    bool loeseBindung(int wertungsrichterId, const QString &wer);
    bool setzeGeraetename(int wertungsrichterId, const QString &name, const QString &wer);

    // --- Sitzungen ---
    DigiAntwort anmelden(const QJsonObject &anfrage, const QHostAddress &von);
    DigiAntwort abmelden(const QString &token);
    bool beendeSitzung(int wertungsrichterId, const QString &wer);
    // Sitzung zum Token; zählt als Kontakt. Sonst null mit der Antwort für das Gerät.
    DigiSitzung *sitzung(const QString &token, DigiAntwort *fehler);
    qsizetype sitzungen() const { return m_sitzungen.size(); }
    // Ohne Kontakt länger als `frist` ms gilt ein Gerät als getrennt.
    void pruefeVerbindungen(qint64 frist);
    // {id, kennung, name, sprache, angemeldet, verbunden, …} für den Gerätestatus.
    QJsonObject geraetestatus(int wertungsrichterId, qint64 nun) const;
    // Sitzung, aus der ein QR-Film stammt: meist gerade erst verdrängt.
    struct Filmsitzung {
        QString token;
        int wertungsrichterId = 0;
    };
    std::optional<Filmsitzung> sitzungDesFilms(const QByteArray &filmkennung) const;

private:
    struct Bindung {
        QString geraet;
        QString name;
    };
    struct Schein {
        int wertungsrichterId = 0;
        QString geraet;
        qint64 bis = 0;
    };
    // Falsche PINs einer Adresse in den letzten 60 s. Eine gültige löscht sie nicht: Sonst probierte jemand mit eigener PIN
    // unbegrenzt fremde durch. Dafür darf eine Adresse, hinter der mehrere Wertungsrichter sitzen, je Person einen mehr.
    struct Pinbremse {
        QList<qint64> fehler;
        QHash<int, qint64> gueltig; // WR-ID → letzte gültige PIN von dieser Adresse
        qint64 gesperrtBis = 0;
        int fehlversuch(qint64 nun, int grenze); // Fehler im Zeitraum; sperrt ab der Grenze
        int restSekunden(qint64 nun) const { return int((gesperrtBis - nun + 999) / 1000); }
    };
    // Womit sich jemand anmeldet; wertungsrichterId 0 = damit kommt niemand herein.
    struct Ausweis {
        int wertungsrichterId = 0;
        bool perToken = false;
    };
    Ausweis pruefeAusweis(const QJsonObject &anfrage, int ausSchein) const;
    DigiAntwort weiseAb(Pinbremse &bremse, qint64 nun, bool mitToken, const QString &geraet, const QString &adresse);
    std::optional<DigiAntwort> besetzt(int wertungsrichterId, const QString &geraet, bool ersetzen);
    void verdraenge(int wertungsrichterId, const QString &geraet, const QString &adresse);

    QString neuePin() const;
    QJsonObject stelleScheinAus(int wertungsrichterId, const QString &geraet);
    QStringList sitzungenVon(int wertungsrichterId) const;
    void beendeSitzungenVon(int wertungsrichterId);
    QString digiText(const QString &geraet) const;
    QString geraetText(int wertungsrichterId, const QString &geraet) const;
    QString wrText(int wertungsrichterId) const;
    // Protokollieren, sofort sichern, Anzeige auffrischen.
    void melde(const QString &art, const QString &text, const QJsonObject &daten);

    const DigiStand &m_stand;
    Umgebung m_umgebung;
    QHash<int, QString> m_pins;   // WR-ID → PIN
    QHash<int, QString> m_tokens; // WR-ID → Einmal-Token
    QHash<QString, DigiSitzung> m_sitzungen;
    QHash<QString, int> m_verdraengt; // ehemalige Sitzung → WR-ID
    QHash<QString, int> m_beendet;    // vom Turnierrechner beendete Sitzung → WR-ID
    QHash<int, Bindung> m_bindungen;  // WR-ID → gebundenes Gerät
    QHash<QString, Pinbremse> m_fehlversuche; // Adresse → Bremse der Anmeldung
    QHash<QString, Pinbremse> m_pinFragen;    // ebenso für fragePin
    QHash<QString, Schein> m_scheine;         // nur im Speicher
    QHash<QString, GebundenesDigi> m_digis;
    QString m_rechner;  // Fingerabdruck dieses Rechners, leer = unbekannt
    QString m_digisVon; // Rechner, für den m_digis gilt (aus der Ablage)
};

} // namespace tz
