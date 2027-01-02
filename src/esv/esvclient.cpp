#include "esvclient.h"

#include "abgleich/antwortaufzeichnung.h"
#include "esvaufzeichnung.h"

#include "esvjson.h"
#include "kern/qsatz.h"

#include "http/einmalsenden.h"

#include <QHostAddress>
#include <QNetworkRequest>
#include <QUuid>

#include <utility>

namespace tz {

namespace {

constexpr qint64 kMaxAntwort = 256ll * 1024 * 1024;
constexpr char kZuGross[] = "tzZuGross";
const QString kApi = QStringLiteral("/api/v1");

int status(const QNetworkReply *a) { return a->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(); }

// Ein Abschnitt des Pfads; das Komma trennt Ranglisten und bleibt stehen.
QString abschnitt(const QString &s)
{
    return QString::fromLatin1(QUrl::toPercentEncoding(s.trimmed(), ","));
}

// Für Köpfe: keine Steuerzeichen, kein Zeilenumbruch, nur ASCII.
QByteArray kopfwert(const QString &s)
{
    QByteArray b;
    for (const QChar c : s.trimmed())
        b += c.unicode() >= 0x20 && c.unicode() < 0x7f ? static_cast<char>(c.unicode()) : '_';
    return b;
}

} // namespace

QUrl esvBasis(const QString &eingabe, QString *grund)
{
    const auto ohne = [&](const QString &g) {
        if (grund)
            *grund = g;
        return QUrl();
    };
    QString s = eingabe.trimmed();
    if (s.isEmpty())
        return ohne(EsvClient::tr("Die Adresse der ESV fehlt. Der DTV nennt sie zusammen mit dem Kennschlüssel."));
    if (!s.contains(QStringLiteral("://")))
        s.prepend(QStringLiteral("https://"));
    QUrl u(s, QUrl::StrictMode);
    if (!u.isValid() || u.host().isEmpty() || !u.userInfo().isEmpty() || u.hasQuery() || u.hasFragment())
        return ohne(EsvClient::tr("Das ist keine brauchbare Adresse. Beispiel: https://esv.example.org"));
    const bool hier = u.host() == QLatin1String("localhost") || QHostAddress(u.host()).isLoopback();
    if (u.scheme() != QLatin1String("https") && !(hier && u.scheme() == QLatin1String("http")))
        return ohne(EsvClient::tr("Die Adresse muss mit https:// beginnen, sonst gingen die Zugangsdaten offen durchs Netz."));
    QString pfad = u.path();
    while (pfad.endsWith(QLatin1Char('/')))
        pfad.chop(1);
    if (pfad.endsWith(kApi, Qt::CaseInsensitive))
        pfad.chop(kApi.size());
    u.setPath(pfad);
    return u;
}

QByteArray esvMedientyp(const QByteArray &name)
{
    return "application/vnd.tanzsport.esv.v1." + name + ".l2+json";
}

QByteArray esvUserAgent(const QString &programm, const QString &programmversion, const QString &token)
{
    QByteArray name = kopfwert(programm).replace(' ', '-').replace('/', '-').replace(';', '-');
    if (name.isEmpty())
        name = "Tanzturnier";
    QByteArray v = kopfwert(programmversion).replace(' ', '-').replace(';', '-');
    if (v.isEmpty())
        v = "0";
    return name + '/' + v + "; Token=" + kopfwert(token);
}

QByteArray esvUserAgentAus(const QString &kennung, const QString &token)
{
    QString k = kennung;
    if (const qsizetype i = k.indexOf(QLatin1String("Token="), 0, Qt::CaseInsensitive); i >= 0)
        k.truncate(i);
    QByteArray wert = kopfwert(k).trimmed();
    while (wert.endsWith(';') || wert.endsWith(' '))
        wert.chop(1);
    if (wert.isEmpty())
        wert = "Tanzturnier/0";
    return wert + "; Token=" + kopfwert(token);
}

QString esvJahrhinweis(int gefragt, int geliefert, const QString &ablehnung)
{
    if (gefragt <= 0 || geliefert <= 0 || gefragt == geliefert)
        return {};
    const QString t = EsvClient::tr("Die ESV gibt die Lizenzen für %1 nicht heraus. Geladen ist der Stand für %2; ob die Lizenzen auch %1 gelten, ist nicht geprüft.")
                          .arg(gefragt)
                          .arg(geliefert);
    return ablehnung.isEmpty() ? t : t + QLatin1Char(' ') + ablehnung;
}

EsvClient::EsvClient(QObject *eltern) : QObject(eltern)
{
    m_netz.setRedirectPolicy(QNetworkRequest::ManualRedirectPolicy);
}

EsvClient::~EsvClient()
{
    abbrechen();
}

void EsvClient::setzeZugang(const EsvZugang &zugang)
{
    abbrechen();
    m_zugang = {zugang.benutzer.trimmed(), zugang.kennwort, zugang.token.trimmed()};
}

bool EsvClient::setzeBasis(const QUrl &basis)
{
    const QUrl u = esvBasis(basis.toString());
    if (!u.isValid())
        return false;
    abbrechen();
    m_basis = u;
    return true;
}

void EsvClient::setzeKennung(const QString &kennung)
{
    m_kennung = kennung.trimmed();
}

void EsvClient::setzeProgramm(const QString &name, const QString &version)
{
    m_programm = name;
    m_programmversion = version;
}

void EsvClient::abbrechen()
{
    const bool war = wartend() > 0;
    m_schlange.clear();
    if (QNetworkReply *a = m_laufend) {
        m_laufend = nullptr;
        a->disconnect(this);
        a->abort();
        a->deleteLater();
    }
    if (war)
        emit wartendGeaendert();
}

// --- Anfragen -------------------------------------------------------------

void EsvClient::stelle(Auftrag auftrag)
{
    if (!bereit()) {
        // Wie jede Antwort erst nach der Rückkehr des Aufrufers.
        const QString text = !m_basis.isValid() ? tr("Die Adresse der ESV ist nicht eingetragen.")
                             : m_zugang.token.isEmpty() ? tr("Der Kennschlüssel des Programms für die ESV ist nicht eingetragen.")
                                                        : tr("Die Zugangsdaten für die ESV sind nicht eingetragen.");
        QMetaObject::invokeMethod(
            this, [fertig = std::move(auftrag.fertig), text] { fertig({{EsvFehler::Art::KeinZugang, 0, text, {}}, {}}); },
            Qt::QueuedConnection);
        return;
    }
    m_schlange.push_back(std::move(auftrag));
    emit wartendGeaendert();
    weiter();
}

void EsvClient::weiter()
{
    if (m_laufend || m_schlange.empty())
        return;
    Auftrag auftrag = std::move(m_schlange.front());
    m_schlange.pop_front();

    QUrl url = m_basis;
    url.setPath(m_basis.path(QUrl::FullyEncoded) + kApi + auftrag.pfad, QUrl::StrictMode);
    if (!auftrag.abfrage.isEmpty())
        url.setQuery(auftrag.abfrage, QUrl::StrictMode);
    QNetworkRequest r(url);
    // Anmeldung gleich mitschicken (Doku: jeder Aufruf trägt sie), nicht erst auf Nachfrage.
    r.setRawHeader("Authorization", "Basic " + (m_zugang.benutzer + QLatin1Char(':') + m_zugang.kennwort).toUtf8().toBase64());
    r.setRawHeader("User-Agent", m_kennung.isEmpty() ? esvUserAgent(m_programm, m_programmversion, m_zugang.token)
                                                     : esvUserAgentAus(m_kennung, m_zugang.token));
    r.setRawHeader("X-Token", kopfwert(m_zugang.token));
    if (!auftrag.annehmen.isEmpty())
        r.setRawHeader("Accept", auftrag.annehmen);
    r.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    r.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    r.setAttribute(QNetworkRequest::AuthenticationReuseAttribute, QNetworkRequest::Manual);
    r.setTransferTimeout(m_frist); // Stillstand, nicht Gesamtdauer
    QNetworkReply *a = nullptr;
    if (auftrag.schreiben) {
        r.setRawHeader("Content-Type", auftrag.inhaltstyp);
        a = sendeEinmal(m_netz, r, QByteArrayLiteral("POST"), auftrag.rumpf);
    } else {
        a = m_netz.get(r);
    }
    m_laufend = a;
    m_still.start();
    m_empfangen = 0;
    connect(a, &QNetworkReply::uploadProgress, this, [this, a] {
        if (a == m_laufend)
            m_still.start();
    });
    // Nicht über downloadProgress: Qt drosselt es, kleine Stücke fielen unter den Tisch.
    connect(a, &QNetworkReply::readyRead, this, [this, a] {
        if (a == m_laufend) {
            m_still.start();
            m_empfangen = a->bytesAvailable(); // gelesen wird erst am Ende
        }
    });
    connect(a, &QNetworkReply::downloadProgress, this, [a](qint64 da, qint64) {
        if (da > kMaxAntwort) {
            a->setProperty(kZuGross, true);
            a->abort();
        }
    });
    connect(a, &QNetworkReply::finished, this, [this, a, auftrag = std::move(auftrag)]() mutable {
        a->deleteLater();
        if (a == m_laufend)
            beantworte(a, std::move(auftrag));
    });
}

void EsvClient::beantworte(QNetworkReply *a, Auftrag auftrag)
{
    m_laufend = nullptr;
    const QByteArray inhalt = a->readAll();
    Roh roh;
    roh.fehler = fehlerAus(a, inhalt, auftrag.schreiben);
    roh.inhalt = inhalt;
    zeichneAuf(a, auftrag, inhalt);
    if (!auftrag.ohneJahr.isEmpty() && roh.fehler.art == EsvFehler::Art::Ungueltig) {
        auftrag.pfad = std::exchange(auftrag.ohneJahr, QString());
        auftrag.abgelehnt = roh.fehler;
        m_schlange.push_front(std::move(auftrag)); // vor allem, was schon wartet
        weiter();
        return;
    }
    if (auftrag.abgelehnt) {
        roh.ablehnung = auftrag.abgelehnt.text;
        // Zweimal 400: Am Jahr allein liegt es nicht. Der erste Wortlaut gilt der eigentlichen Frage.
        if (roh.fehler.art == EsvFehler::Art::Ungueltig) {
            roh.fehler = auftrag.abgelehnt;
            roh.fehler.text += QLatin1Char(' ') + tr("Auch ohne Angabe des Jahres lehnt sie ab.");
        }
    }
    emit wartendGeaendert();
    const QPointer<EsvClient> ich(this);
    auftrag.fertig(roh); // darf neue Anfragen stellen oder diesen Client löschen
    if (ich)
        weiter();
}

void EsvClient::zeichneAuf(QNetworkReply *a, const Auftrag &auftrag, QByteArray inhalt) const
{
    const int code = status(a);
    if (m_aufzeichnung.isEmpty() || auftrag.schreiben || !esvAntwortAufzeichenbar(auftrag.pfad, code))
        return;
    // Zugangsdaten nie ablegen, falls eine Meldung sie wiederholt. Das Kennwort kann ein gewöhnliches Wort sein,
    // deshalb nur in Fehlerantworten: Gelieferte Daten sollen im Wortlaut bleiben.
    verdeckeGeheimnis(inhalt, QString::fromLatin1((m_zugang.benutzer + QLatin1Char(':') + m_zugang.kennwort).toUtf8().toBase64()));
    verdeckeGeheimnis(inhalt, m_zugang.token);
    if (code >= 400)
        verdeckeGeheimnis(inhalt, m_zugang.kennwort);
    if (!schreibeAntwort(m_aufzeichnung, auftrag.pfad, code, inhalt))
        qWarning("ESV: Die Antwort ließ sich nicht aufzeichnen.");
}

QString EsvClient::ohneZugangsdaten(const QString &text) const
{
    QByteArray t = text.toUtf8();
    verdeckeGeheimnis(t, QString::fromLatin1((m_zugang.benutzer + QLatin1Char(':') + m_zugang.kennwort).toUtf8().toBase64()));
    verdeckeGeheimnis(t, m_zugang.token);
    verdeckeGeheimnis(t, m_zugang.kennwort);
    return QString::fromUtf8(t);
}

void EsvClient::verdecke(EsvAntwort &a) const
{
    a.fehler = ohneZugangsdaten(a.fehler);
    a.detail = ohneZugangsdaten(a.detail);
}

// Warum gar keine Antwort der ESV kam.
EsvFehler EsvClient::ohneAntwort(QNetworkReply::NetworkError grund, bool schreiben)
{
    if (grund == QNetworkReply::SslHandshakeFailedError)
        return {EsvFehler::Art::Zertifikat, 0, tr("Das Zertifikat der ESV ist nicht gültig. Es wurde nichts übertragen."), {}};
    const bool stumm = grund == QNetworkReply::OperationCanceledError || grund == QNetworkReply::TimeoutError;
    // Abgerissen nach dem Senden (auch: Qt durfte nicht noch einmal senden) ist so offen wie keine Antwort.
    const bool abgerissen = grund == QNetworkReply::RemoteHostClosedError || grund == QNetworkReply::ContentReSendError;
    if ((stumm || abgerissen) && schreiben)
        return {EsvFehler::Art::Netz, 0,
                tr("Die ESV hat nicht geantwortet. Ob die Daten angekommen sind, ist offen; bitte im Vereinsportal nachsehen "
                   "oder noch einmal senden."),
                {}};
    return {EsvFehler::Art::Netz, 0,
            stumm ? tr("Die ESV antwortet nicht.") : tr("Die ESV ist nicht erreichbar. Besteht eine Verbindung zum Internet?"), {}};
}

// Die ESV hält die Daten für ungültig. Ihr Wortlaut sagt als Einziges, was ihr nicht passt. Beim Senden zeigt der Dialog `detail` selbst an.
QString EsvClient::textUngueltig(const EsvAntwort &antwort, const QByteArray &inhalt, bool schreiben) const
{
    QStringList wortlaut{antwort.fehler};
    if (!schreiben && antwort.detail != antwort.fehler)
        wortlaut << antwort.detail;
    wortlaut.removeAll(QString());
    if (wortlaut.isEmpty() && !schreiben && !inhalt.trimmed().startsWith('<')) // kein Antwortobjekt der Doku: was sonst kam, außer HTML
        wortlaut << QString::fromUtf8(inhalt.left(1000));
    const QString w = ohneZugangsdaten(wortlaut.join(QStringLiteral("; "))).simplified().left(300);
    return w.isEmpty() ? tr("Die ESV hält die Daten für ungültig (400).") : tr("Die ESV hält die Daten für ungültig (400): %1").arg(w);
}

QString EsvClient::textAnmeldung(const QString &wortlaut)
{
    return wortlaut.isEmpty() ? tr("Die ESV lehnt die Anmeldung ab: Benutzername, Kennwort oder Kennschlüssel stimmen nicht.")
                              : tr("Die ESV lehnt die Anmeldung ab: Benutzername, Kennwort oder Kennschlüssel stimmen nicht (%1).").arg(wortlaut.left(200));
}

EsvFehler EsvClient::fehlerAus(QNetworkReply *a, const QByteArray &inhalt, bool schreiben) const
{
    using Art = EsvFehler::Art;
    const int s = status(a);
    EsvAntwort antwort = liesEsvAntwort(inhalt.left(256 * 1024));
    const bool nenntToken = antwort.fehler.contains(QLatin1String("Token"), Qt::CaseInsensitive);
    verdecke(antwort); // gilt für jeden Text unten
    if (a->property(kZuGross).toBool() && !schreiben)
        return {Art::Antwort, s, tr("Die Antwort der ESV ist zu groß."), {}};
    if (s == 0)
        return ohneAntwort(a->error(), schreiben);
    // Maßgeblich ist der HTTP-Code. Meldet die ESV bei 2xx im Rumpf einen Fehlercode, gilt der.
    int code = s;
    if (s >= 200 && s < 300) {
        // Beim Schreiben verspricht die Doku immer ein Antwortobjekt. Fehlt es (Wartungsseite, Zwischenrechner,
        // abgebrochene Antwort), hat die ESV nichts angenommen, was wir wüssten.
        if (schreiben && antwort.code < 400 && (antwort.code < 200 || antwort.code >= 300))
            return {Art::Antwort, s,
                    tr("Die Antwort der ESV ist nicht lesbar. Ob die Daten angekommen sind, ist offen; bitte im Vereinsportal nachsehen "
                       "oder noch einmal senden."),
                    {}};
        if (antwort.code < 400)
            return {};
        code = antwort.code;
    }
    const auto f = [&](Art art, const QString &text) { return EsvFehler{art, code, text, antwort.detail}; };
    // Lehnt die ESV eine Meldung ab, sagt ihr Feld „fehler“ warum.
    const auto mitGrund = [&](Art art, const QString &text) {
        const QString grund = schreiben ? antwort.fehler.simplified().left(300) : QString();
        return f(art, grund.isEmpty() ? text : text + QLatin1Char(' ') + tr("Grund laut ESV: %1").arg(grund));
    };
    switch (code) {
    case 400:
        return f(Art::Ungueltig, textUngueltig(antwort, inhalt, schreiben));
    case 401:
    case 403:
        // Die ESV antwortet auch bei fehlendem oder falschem Kennschlüssel mit 403 („Kein gültiges API-Token“,
        // beobachtet 2026-12-24 ohne Anmeldung); ihr Wortlaut sagt, woran es liegt.
        if (nenntToken)
            return f(Art::Token, tr("Die ESV lehnt den Kennschlüssel des Programms ab (403: %1).").arg(antwort.fehler.left(200)));
        return f(Art::Anmeldung, textAnmeldung(antwort.fehler));
    case 404:
        return f(Art::NichtGefunden, tr("Die ESV kennt diesen Eintrag nicht."));
    case 405:
        return mitGrund(Art::ZuFrueh, tr("Die ESV nimmt das Ergebnis erst ab Turnierbeginn an."));
    case 406:
        return f(Art::Medientyp, tr("Die ESV unterstützt die Fassung 2.0 der Schnittstelle hier nicht (406)."));
    case 409:
        return f(Art::Konflikt, antwort.fehler.isEmpty() ? tr("Die Aufstellung passt nicht zur vorliegenden Startkarte (409).") : antwort.fehler.left(300));
    case 415:
        return f(Art::ProgrammVeraltet, tr("Die ESV verlangt eine neuere Version des Programms."));
    case 601:
        return f(Art::Token, tr("Die ESV lehnt den Kennschlüssel des Programms ab."));
    case 602:
        return mitGrund(Art::Geschlossen, tr("Das Turnier ist bei der ESV bereits hochgeladen und geschlossen."));
    case 603:
        return mitGrund(Art::NachFrist, tr("Die Frist für das Hochladen ist vorbei; die ESV rechnet das Turnier der nächsten Woche zu."));
    case 604:
        return mitGrund(Art::Unvollstaendig, tr("Die ESV hält das Ergebnis für unvollständig."));
    case 605:
        return mitGrund(Art::NichtStartberechtigt, tr("Ein Starter ist laut ESV in dieser Turnierart nicht startberechtigt."));
    case 606:
        return mitGrund(Art::Empfang, tr("Die Daten sind bei der ESV unvollständig angekommen. Bitte noch einmal senden."));
    case 610:
        return f(Art::Sandbox, tr("Die Testumgebung der ESV lehnt ab: Die Turnier-ID gehört zum Arbeitssystem."));
    default:
        break;
    }
    if (code >= 300 && code < 400)
        return f(Art::Antwort, tr("Die Adresse der ESV leitet weiter. Es wurde nichts übertragen."));
    if (code >= 500 && code < 600)
        return f(Art::Server, tr("Bei der ESV ist ein Fehler aufgetreten (%1). Bitte später noch einmal versuchen.").arg(code));
    if (!antwort.fehler.isEmpty())
        return f(Art::Abgewiesen, tr("Die ESV lehnt ab: %1 (Code %2)").arg(antwort.fehler).arg(code));
    return f(Art::Abgewiesen, tr("Die ESV lehnt ab (Code %1).").arg(code));
}

template <typename T, typename L>
EsvClient::Fertig EsvClient::lesend(EsvRueckruf<T> antwort, L lies)
{
    return [antwort = std::move(antwort), lies](const Roh &r) {
        EsvErgebnis<T> e;
        e.fehler = r.fehler;
        e.ablehnung = r.ablehnung;
        if (!r.fehler) {
            bool ok = false;
            e.wert = lies(r.inhalt, &ok);
            if (!ok) {
                e.wert = {};
                e.fehler = {EsvFehler::Art::Antwort, 200, tr("Die Antwort der ESV ist nicht lesbar."), {}};
            }
        }
        antwort(e);
    };
}

void EsvClient::hole(const QString &pfad, const QByteArray &name, Fertig fertig)
{
    Auftrag a;
    a.pfad = pfad;
    a.annehmen = esvMedientyp(name);
    a.fertig = std::move(fertig);
    stelle(std::move(a));
}

void EsvClient::holeLizenzen(const QString &pfad, int jahr, const QByteArray &name, Fertig fertig)
{
    Auftrag a;
    a.pfad = jahr > 0 ? pfad + QStringLiteral("/%1").arg(jahr) : pfad;
    if (jahr > 0)
        a.ohneJahr = pfad;
    a.annehmen = esvMedientyp(name);
    a.fertig = std::move(fertig);
    stelle(std::move(a));
}

void EsvClient::sende(const QString &pfad, const QByteArray &inhaltstyp, const QByteArray &rumpf, EsvRueckruf<EsvAntwort> antwort)
{
    // Ohne Daten kein Senden: So bleibt die Sperre für TAF-Turniere (esv/ergebnis.cpp) auch
    // dann dicht, wenn ein Aufrufer die Befunde der Ergebnisdatei nicht ansieht.
    if (rumpf.isEmpty()) {
        EsvErgebnis<EsvAntwort> e;
        e.fehler.art = EsvFehler::Art::Ungueltig;
        e.fehler.text = QSATZ("Es gibt keine Daten zu senden.");
        QMetaObject::invokeMethod(this, [e, antwort = std::move(antwort)] { antwort(e); }, Qt::QueuedConnection);
        return;
    }
    Auftrag a;
    a.pfad = pfad;
    a.schreiben = true;
    a.annehmen = "application/json"; // das Antwortobjekt hat keinen eigenen Medientyp
    a.inhaltstyp = inhaltstyp;
    a.rumpf = rumpf;
    a.fertig = [this, antwort = std::move(antwort)](const Roh &r) {
        EsvErgebnis<EsvAntwort> e;
        e.fehler = r.fehler;
        e.wert = liesEsvAntwort(r.inhalt.left(256 * 1024));
        verdecke(e.wert);
        if (e.wert.code == 0)
            e.wert.code = r.fehler.code;
        antwort(e);
    };
    stelle(std::move(a));
}

// --- Aufrufe --------------------------------------------------------------

void EsvClient::pruefeVerbindung(std::function<void(bool, const QString &)> antwort)
{
    // Die Liste der Veranstaltungen ist der erste Schritt jedes Ablaufs und klein.
    veranstaltungen([antwort = std::move(antwort)](const EsvErgebnis<QList<EsvVeranstaltungKurz>> &e) {
        if (e.fehler.art == EsvFehler::Art::Antwort && e.fehler.code == 200)
            return antwort(false, tr("Unter dieser Adresse antwortet etwas anderes als die ESV."));
        if (!e.ok())
            return antwort(false, e.fehler.text);
        antwort(true, tr("Verbunden. Die ESV nimmt Zugangsdaten und Kennschlüssel an (%n Veranstaltung(en) sichtbar).", nullptr,
                         static_cast<int>(e.wert.size())));
    });
}

void EsvClient::veranstaltungen(EsvRueckruf<QList<EsvVeranstaltungKurz>> antwort)
{
    hole(QStringLiteral("/veranstaltungen"), "veranstaltungsliste",
         lesend<QList<EsvVeranstaltungKurz>>(std::move(antwort), liesEsvVeranstaltungen));
}

void EsvClient::veranstaltung(int id, EsvRueckruf<EsvVeranstaltung> antwort)
{
    // Der Pfad heißt bei der ESV „turniere“, geliefert wird die Veranstaltung.
    hole(QStringLiteral("/turniere/%1").arg(id), "veranstaltung", lesend<EsvVeranstaltung>(std::move(antwort), liesEsvVeranstaltung));
}

void EsvClient::startliste(int veranstaltung, EsvRueckruf<EsvStartliste> antwort)
{
    hole(QStringLiteral("/startliste/veranstaltung/%1").arg(veranstaltung), "startliste",
         lesend<EsvStartliste>(std::move(antwort), liesEsvStartliste));
}

void EsvClient::startaufstellung(int turnierId, int mannschaftId, int startkarte, const QString &gelesen, const QDateTime &zeitpunkt,
                                 EsvRueckruf<EsvStartaufstellung> antwort)
{
    Auftrag a;
    a.pfad = QStringLiteral("/startaufstellung/%1/%2").arg(turnierId).arg(mannschaftId);
    a.abfrage = QStringLiteral("startkarte=%1").arg(startkarte);
    const auto dazu = [&](const char *name, const QString &wert) {
        a.abfrage += QLatin1Char('&') + QLatin1String(name) + QLatin1Char('=') + QString::fromLatin1(QUrl::toPercentEncoding(wert)); // „+“ als %2B
    };
    if (!gelesen.isEmpty())
        dazu("gelesen", gelesen);
    if (zeitpunkt.isValid())
        dazu("zeitpunkt", zeitpunkt.toOffsetFromUtc(zeitpunkt.offsetFromUtc()).toString(Qt::ISODate));
    a.annehmen = "application/json"; // kein eigener Medientyp
    a.fertig = [this, fertig = lesend<EsvStartaufstellung>(std::move(antwort), liesEsvStartaufstellung), turnierId, mannschaftId](Roh r) {
        // 404 heißt hier meist „keine Aufstellung“; was genau, sagt nur die ESV.
        if (const QString f = liesEsvAntwort(r.inhalt.left(256 * 1024)).fehler; r.fehler.art == EsvFehler::Art::NichtGefunden && !f.isEmpty())
            r.fehler.text = ohneZugangsdaten(f).left(300);
        if (!r.fehler)
            if (const EsvStartaufstellung e = liesEsvStartaufstellung(r.inhalt); e.turnier != turnierId || e.mannschaft != mannschaftId)
                r.inhalt.clear(); // Antwort zu einem anderen Team: wie unlesbar
        fertig(r);
    };
    stelle(std::move(a));
}

void EsvClient::startlisteWettbewerbsart(const QString &wettbewerbsart, EsvRueckruf<EsvStartliste> antwort)
{
    hole(QStringLiteral("/startliste/wettbewerbsart/") + abschnitt(wettbewerbsart), "startliste",
         lesend<EsvStartliste>(std::move(antwort), liesEsvStartliste));
}

void EsvClient::ranglisten(const QStringList &ids, const QDate &stichtag, EsvRueckruf<QList<EsvRangliste>> antwort)
{
    QStringList l;
    for (const QString &id : ids)
        if (!id.trimmed().isEmpty())
            l << id.trimmed();
    QString pfad = QStringLiteral("/ranglisten/");
    if (stichtag.isValid())
        pfad += stichtag.toString(QStringLiteral("ddMMyyyy")) + QLatin1Char('/');
    hole(pfad + abschnitt(l.join(QLatin1Char(','))), "ranglisten", lesend<QList<EsvRangliste>>(std::move(antwort), liesEsvRanglisten));
}

template <typename T>
EsvRueckruf<T> EsvClient::mitJahr(int jahr, EsvRueckruf<T> antwort)
{
    return [jahr, antwort = std::move(antwort)](const EsvErgebnis<T> &r) {
        EsvErgebnis<T> e = r;
        e.jahr = jahr > 0 && e.ablehnung.isEmpty() ? jahr : QDate::currentDate().year();
        antwort(e);
    };
}

void EsvClient::funktionaer(const QString &personenId, int jahr, EsvRueckruf<EsvLizenztraeger> antwort)
{
    holeLizenzen(QStringLiteral("/funktionaer/") + abschnitt(personenId), jahr, "funktionaer",
                 lesend<EsvLizenztraeger>(mitJahr(jahr, std::move(antwort)), liesEsvFunktionaer));
}

void EsvClient::funktionaere(int jahr, EsvRueckruf<QList<EsvLizenztraeger>> antwort)
{
    holeLizenzen(QStringLiteral("/funktionaere"), jahr, "funktionaere",
                 lesend<QList<EsvLizenztraeger>>(mitJahr(jahr, std::move(antwort)), liesEsvFunktionaere));
}

void EsvClient::aufstiegstabellen(const QString &wettbewerbsart, int jahr, EsvRueckruf<QList<EsvAufstiegstabellen>> antwort)
{
    hole(QStringLiteral("/aufstiegstabelle/%1/%2").arg(abschnitt(wettbewerbsart)).arg(jahr), "aufstiegstabellen",
         lesend<QList<EsvAufstiegstabellen>>(std::move(antwort), liesEsvAufstiegstabellen));
}

void EsvClient::sendeErgebnis(int turnierId, const QByteArray &daten, EsvRueckruf<EsvAntwort> antwort)
{
    sende(QStringLiteral("/ergebnis/%1").arg(turnierId), esvMedientyp("ergebnis"), daten, std::move(antwort));
}

void EsvClient::sendeAusfall(int turnierId, const QByteArray &daten, EsvRueckruf<EsvAntwort> antwort)
{
    sende(QStringLiteral("/ausgefallen/%1").arg(turnierId), esvMedientyp("turnierausfall"), daten, std::move(antwort));
}

void EsvClient::sendeWrZettelPdf(int turnierId, const QList<EsvPdf> &dateien, EsvRueckruf<EsvAntwort> antwort)
{
    // Von Hand gebaut, damit die Teile genau der Doku entsprechen (Name frei, Dateiname, application/pdf).
    const QByteArray grenze = "tz-" + QUuid::createUuid().toByteArray(QUuid::WithoutBraces);
    QByteArray rumpf;
    int n = 0;
    for (const EsvPdf &d : dateien) {
        QByteArray name = kopfwert(d.dateiname).replace('"', '_').replace('\\', '_').replace('/', '_');
        if (name.isEmpty())
            name = "wrzettel" + QByteArray::number(n + 1) + ".pdf";
        rumpf += "--" + grenze + "\r\nContent-Disposition: form-data; name=\"pdf" + QByteArray::number(++n) + "\"; filename=\"" + name
                 + "\"\r\nContent-Type: application/pdf\r\n\r\n" + d.inhalt + "\r\n";
    }
    rumpf += "--" + grenze + "--\r\n";
    sende(QStringLiteral("/wrzettelpdf/%1").arg(turnierId), "multipart/form-data; boundary=" + grenze, rumpf, std::move(antwort));
}

void EsvClient::sendeWrZettelDigital(int turnierId, const QString &runde, const QByteArray &daten, EsvRueckruf<EsvAntwort> antwort)
{
    sende(QStringLiteral("/wrzetteldigi/%1/%2").arg(turnierId).arg(abschnitt(runde)), esvMedientyp("wrzettel"), daten, std::move(antwort));
}

} // namespace tz
