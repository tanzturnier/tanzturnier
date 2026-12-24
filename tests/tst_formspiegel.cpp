// Brücke zwischen Qt-Feldern und Systemformular (app/nativ/formspiegel.h) mit
// einem nachgebauten Formular: Eingaben kommen im Qt-Feld an und lösen dessen
// Signale aus; gesperrte oder abgelehnte Eingaben werden zurückgenommen.
#include "nativ/formspiegel.h"
#include "nativ/nativformular.h"

#include <QApplication>
#include <QComboBox>
#include <QDateEdit>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSignalSpy>
#include <QTest>
#include <QTimeEdit>

using namespace tz;

namespace {

class Attrappe final : public NativFormular {
public:
    explicit Attrappe(QObject *eltern) : NativFormular(eltern) {}
    QWidget *ansicht() override { return nullptr; }
    void setzeInhalt(const QJsonObject &i) override { inhalt = i; }
    bool probeTippen(const QString &) override { return false; }
    QJsonObject feld(const QString &id) const
    {
        for (const QJsonValue &g : inhalt[QStringLiteral("gruppen")].toArray())
            for (const QJsonValue &f : g.toObject()[QStringLiteral("felder")].toArray())
                if (f.toObject()[QStringLiteral("id")] == id)
                    return f.toObject();
        return {};
    }
    QString wert(const char *id) const { return feld(QLatin1String(id))[QStringLiteral("wert")].toString(); }
    QJsonObject inhalt;
};

} // namespace

class FormSpiegelTest : public QObject {
    Q_OBJECT
private slots:
    void init()
    {
        m_eltern = new QObject;
        m_a = new Attrappe(m_eltern);
        m_gesperrt = false;
        m_anfragen = 0;
        m_s = new FormSpiegel(m_a, [this] { ++m_anfragen; return m_gesperrt; }, m_eltern);
        m_s->gruppe(QStringLiteral("G"), [] { return QStringLiteral("Fuß"); });
    }
    void cleanup() { delete m_eltern; }

    void text()
    {
        QLineEdit e(QStringLiteral("alt"));
        m_s->feld(QStringLiteral("Titel"), &e);
        m_s->spiegele();
        QCOMPARE(m_a->wert("f0"), QStringLiteral("alt"));
        QSignalSpy getippt(&e, &QLineEdit::textEdited), fertig(&e, &QLineEdit::editingFinished);
        emit m_a->verlassen(QStringLiteral("f0"));
        QCOMPARE(fertig.size(), 0); // ohne Eingabe kein Abschluss und keine Sperranfrage
        QCOMPARE(m_anfragen, 0);
        emit m_a->betreten(QStringLiteral("f0"));
        QCOMPARE(m_anfragen, 1);
        emit m_a->geaendert(QStringLiteral("f0"), QStringLiteral("neu "));
        QCOMPARE(getippt.size(), 1);
        QCOMPARE(e.text(), QStringLiteral("neu "));
        QCOMPARE(m_a->wert("f0"), QStringLiteral("neu "));
        emit m_a->verlassen(QStringLiteral("f0"));
        QCOMPARE(fertig.size(), 1);
    }

    void gesperrtNimmtZurueck()
    {
        QLineEdit e(QStringLiteral("alt"));
        QPushButton b;
        m_s->feld(QStringLiteral("Titel"), &e);
        m_s->feld(QStringLiteral("Knopf"), &b);
        QSignalSpy getippt(&e, &QLineEdit::textEdited), geklickt(&b, &QPushButton::clicked);
        m_gesperrt = true;
        emit m_a->geaendert(QStringLiteral("f0"), QStringLiteral("neu"));
        emit m_a->gedrueckt(QStringLiteral("f1"));
        QCOMPARE(getippt.size(), 0);
        QCOMPARE(geklickt.size(), 0);
        QCOMPARE(e.text(), QStringLiteral("alt"));
        QCOMPARE(m_a->wert("f0"), QStringLiteral("alt"));
        m_gesperrt = false;
        emit m_a->gedrueckt(QStringLiteral("f1"));
        QCOMPARE(geklickt.size(), 1);
    }

    void auswahlWirdAbgelehnt()
    {
        QComboBox c;
        c.addItems({QStringLiteral("lang a"), QStringLiteral("lang b")});
        m_s->feld(QStringLiteral("Wahl"), &c, {QStringLiteral("A")});
        connect(&c, &QComboBox::activated, &c, [&c](int i) { if (i == 1) c.setCurrentIndex(0); });
        emit m_a->geaendert(QStringLiteral("f0"), QStringLiteral("1"));
        QCOMPARE(m_a->wert("f0"), QStringLiteral("0"));
        const QJsonArray o = m_a->feld(QStringLiteral("f0"))[QStringLiteral("optionen")].toArray();
        QCOMPARE(o.at(0).toObject()[QStringLiteral("titel")].toString(), QStringLiteral("A"));
        QCOMPARE(o.at(1).toObject()[QStringLiteral("titel")].toString(), QStringLiteral("lang b"));
    }

    void datumUndZeit()
    {
        QDateEdit von, bis;
        for (QDateEdit *d : {&von, &bis}) {
            d->setMinimumDate(QDate(2000, 1, 1));
            d->setSpecialValueText(QStringLiteral("–"));
            d->setDate(d->minimumDate());
        }
        QTimeEdit zeit;
        zeit.setMinimumTime(QTime(0, 0));
        zeit.setSpecialValueText(QStringLiteral("–"));
        zeit.setTime(QTime(0, 0));
        m_s->feld(QStringLiteral("Von"), &von);
        m_s->feld(QStringLiteral("Bis"), &bis, {}, &von);
        m_s->feld(QStringLiteral("Zeit"), &zeit);
        m_s->spiegele();
        QCOMPARE(m_a->wert("f0"), QString()); // nicht gesetzt, kein erfundenes Datum
        QCOMPARE(m_a->wert("f2"), QString());
        emit m_a->geaendert(QStringLiteral("f0"), QStringLiteral("2026-12-19"));
        emit m_a->geaendert(QStringLiteral("f2"), QStringLiteral("14:30"));
        QCOMPARE(von.date(), QDate(2026, 12, 19));
        QCOMPARE(zeit.time(), QTime(14, 30));
        QCOMPARE(m_a->wert("f2"), QStringLiteral("14:30"));
        QCOMPARE(m_a->feld(QStringLiteral("f1"))[QStringLiteral("platzhalter")].toString(), QStringLiteral("2026-12-19"));
    }

    void ankreuzlisteUndHinweis()
    {
        QListWidget l;
        for (const char *t : {"Tango", "Samba"}) {
            auto *z = new QListWidgetItem(QLatin1String(t), &l);
            z->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
            z->setCheckState(Qt::Checked);
        }
        QLabel h;
        m_s->ankreuzliste(&l);
        m_s->hinweis(&h);
        QSignalSpy geaendert(&l, &QListWidget::itemChanged);
        emit m_a->geaendert(QStringLiteral("f0_1"), QStringLiteral("0"));
        QCOMPARE(geaendert.size(), 1);
        QCOMPARE(l.item(1)->checkState(), Qt::Unchecked);
        QCOMPARE(m_a->wert("f0_0"), QStringLiteral("1"));
        QCOMPARE(m_a->wert("f0_1"), QStringLiteral("0"));
        QVERIFY(m_a->feld(QStringLiteral("f1")).isEmpty());
        h.setText(QStringLiteral("Achtung"));
        h.setProperty("warnung", true);
        m_s->spiegele();
        QCOMPARE(m_a->feld(QStringLiteral("f1"))[QStringLiteral("art")].toString(), QStringLiteral("warnung"));
        emit m_a->geaendert(QStringLiteral("f0_9"), QStringLiteral("1")); // veraltete Zeile
        emit m_a->geaendert(QStringLiteral("f99"), QStringLiteral("x"));
    }

private:
    QObject *m_eltern = nullptr;
    Attrappe *m_a = nullptr;
    FormSpiegel *m_s = nullptr;
    bool m_gesperrt = false;
    int m_anfragen = 0;
};

int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app(argc, argv);
    FormSpiegelTest t;
    return QTest::qExec(&t, argc, argv);
}

#include "tst_formspiegel.moc"
