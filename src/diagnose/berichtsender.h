// Schickt die Berichte aus dem Ausgang an den Server, einen nach dem anderen. Ohne
// Internet bleiben sie liegen und gehen später hinaus, auch nach einem Neustart.
// Der Server erkennt einen doppelt gesendeten Bericht an der Kennung.
#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QUrl>

class QNetworkReply;

namespace tz {

class Berichtsender : public QObject {
    Q_OBJECT
public:
    explicit Berichtsender(QString basis, QObject *eltern = nullptr);
    ~Berichtsender() override;

    void sende();              // jetzt versuchen; danach von selbst wieder
    bool sendet() const { return !m_laufend.isNull(); }
    void setzeAbstaende(const QList<int> &ms) { m_abstaende = ms; } // Tests
    static QUrl adresse();     // TANZTURNIER_BERICHT_URL ersetzt sie
    static bool netzErlaubt(); // TANZTURNIER_KEIN_NETZ=1: nie

signals:
    void gesendet(const QString &nummer);
    void verschoben(const QString &nummer, const QString &grund); // neuer Versuch folgt
    void leer();                                                  // nichts mehr im Ausgang

private:
    void fertig(QNetworkReply *a, const QString &datei, const QString &nummer);

    QString m_basis;
    QNetworkAccessManager m_netz;
    QPointer<QNetworkReply> m_laufend;
    QTimer m_wieder;
    QList<int> m_abstaende{60'000, 5 * 60'000, 15 * 60'000, 30 * 60'000};
    int m_versuche = 0;
};

} // namespace tz
