// Windows: Formularseite aus WinUI-3-Steuerelementen (nativformular.h) im
// Aufbau der Windows-Einstellungen: Gruppenkopf, darunter eine Karte mit Zeilen.
#include "winui.h"

#include <chrono>
#include <vector>

#include "nativformular.h"

#include "systemfarben.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QGuiApplication>
#include <QHash>
#include <QJsonArray>
#include <QTimer>

namespace tz {

namespace {

// Mittags, damit weder Zeitzone noch Sommerzeit den Tag verschieben.
winrt::Windows::Foundation::DateTime zeitpunkt(const QDate &d)
{
    return winrt::clock::from_time_t(static_cast<time_t>(QDateTime(d, QTime(12, 0)).toSecsSinceEpoch()));
}

QDate tag(const winrt::Windows::Foundation::DateTime &z)
{
    return QDateTime::fromSecsSinceEpoch(static_cast<qint64>(winrt::clock::to_time_t(z))).date();
}

// Was den Aufbau bestimmt, ohne die laufenden Werte.
QJsonArray aufbau(const QJsonArray &gruppen)
{
    QJsonArray aus;
    for (const QJsonValue &gv : gruppen) {
        QJsonObject g = gv.toObject();
        g.remove(QStringLiteral("fuss"));
        QJsonArray felder;
        for (const QJsonValue &fv : g[QStringLiteral("felder")].toArray()) {
            QJsonObject f = fv.toObject();
            f.remove(QStringLiteral("wert"));
            f.remove(QStringLiteral("aktiv"));
            if (f[QStringLiteral("art")] == QStringLiteral("datum"))
                f.remove(QStringLiteral("platzhalter"));
            felder.append(f);
        }
        g[QStringLiteral("felder")] = felder;
        aus.append(g);
    }
    return aus;
}

QString xamlZeile(const QJsonObject &f, bool erste)
{
    const QString id = f[QStringLiteral("id")].toString(), art = f[QStringLiteral("art")].toString();
    const QString titel = f[QStringLiteral("titel")].toString().toHtmlEscaped();
    const QString kopf = QStringLiteral("x:Name='f_%1' AutomationProperties.Name='%2' Grid.Column='1' ").arg(id, titel);
    const bool rechts = art == QLatin1String("knopf") || art == QLatin1String("schalter");
    QString inhalt;
    if (art == QLatin1String("text")) {
        inhalt = QStringLiteral("<TextBox %1 PlaceholderText='%2'/>")
                     .arg(kopf, f[QStringLiteral("platzhalter")].toString().toHtmlEscaped());
    } else if (art == QLatin1String("datum")) {
        inhalt = QStringLiteral("<CalendarDatePicker %1 MinWidth='160' FirstDayOfWeek='Monday' PlaceholderText='Nicht festgelegt' "
                                "DateFormat='{}{day.integer(2)}.{month.integer(2)}.{year.full}'/>")
                     .arg(kopf);
    } else if (art == QLatin1String("zeit")) {
        inhalt = QStringLiteral("<TimePicker %1 ClockIdentifier='24HourClock'/>").arg(kopf);
    } else if (art == QLatin1String("schalter")) {
        inhalt = QStringLiteral("<ToggleSwitch %1 MinWidth='0' OnContent='' OffContent=''/>").arg(kopf);
    } else if (art == QLatin1String("wahl")) {
        inhalt = QStringLiteral("<ComboBox %1 MinWidth='160'/>").arg(kopf);
    } else if (art == QLatin1String("knopf")) {
        inhalt = QStringLiteral("<Button %1/>").arg(kopf);
    } else {
        const bool warnung = art == QLatin1String("warnung");
        return QStringLiteral("<TextBlock x:Name='f_%1' Margin='16,0,16,12' TextWrapping='Wrap' Style='{ThemeResource CaptionTextBlockStyle}' "
                              "Foreground='{ThemeResource %2}'/>")
            .arg(id, warnung ? QStringLiteral("SystemFillColorCautionBrush") : QStringLiteral("TextFillColorSecondaryBrush"));
    }
    return QStringLiteral("<Border Padding='16,10' BorderBrush='{ThemeResource DividerStrokeColorDefaultBrush}' BorderThickness='0,%1,0,0'>"
                          "<Grid ColumnSpacing='16'><Grid.ColumnDefinitions><ColumnDefinition Width='%2'/>"
                          "<ColumnDefinition Width='%3'/></Grid.ColumnDefinitions>"
                          "<TextBlock Text='%4' VerticalAlignment='Center' TextWrapping='Wrap'/>%5</Grid></Border>")
        .arg(erste ? 0 : 1)
        .arg(rechts ? QStringLiteral("*") : QStringLiteral("180"), rechts ? QStringLiteral("Auto") : QStringLiteral("*"),
             titel, inhalt);
}

QString xamlSeite(const QJsonArray &gruppen)
{
    QString x = QStringLiteral(
        "<ScrollViewer xmlns='http://schemas.microsoft.com/winfx/2006/xaml/presentation' "
        "xmlns:x='http://schemas.microsoft.com/winfx/2006/xaml' HorizontalScrollBarVisibility='Disabled' "
        "Background='{ThemeResource SolidBackgroundFillColorBaseBrush}'>"
        "<StackPanel MaxWidth='1000' HorizontalAlignment='Stretch' Padding='4,0,20,24'>");
    for (const QJsonValue &gv : gruppen) {
        const QJsonObject g = gv.toObject();
        const QString titel = g[QStringLiteral("titel")].toString().toHtmlEscaped();
        if (!titel.isEmpty())
            x += QStringLiteral("<TextBlock Text='%1' Margin='0,20,0,8' Style='{ThemeResource BodyStrongTextBlockStyle}'/>").arg(titel);
        x += QStringLiteral("<Border CornerRadius='{ThemeResource ControlCornerRadius}' BorderThickness='1' "
                            "BorderBrush='{ThemeResource CardStrokeColorDefaultBrush}' "
                            "Background='{ThemeResource CardBackgroundFillColorDefaultBrush}'><StackPanel>");
        bool erste = true;
        for (const QJsonValue &f : g[QStringLiteral("felder")].toArray()) {
            x += xamlZeile(f.toObject(), erste);
            erste = false;
        }
        x += QStringLiteral("</StackPanel></Border><TextBlock x:Name='g_%1' Margin='0,8,0,0' TextWrapping='Wrap' "
                            "Style='{ThemeResource CaptionTextBlockStyle}' Foreground='{ThemeResource TextFillColorSecondaryBrush}'/>")
                 .arg(g[QStringLiteral("id")].toString());
    }
    return x + QStringLiteral("</StackPanel></ScrollViewer>");
}

class FormularWin final : public NativFormular {
public:
    explicit FormularWin(QWidget *eltern) : NativFormular(eltern)
    {
        m_wurzel = ctl::Grid();
        m_insel = new Insel(m_wurzel, eltern);
        setzeThema();
        connect(Farbschema::instanz(), &Farbschema::geaendert, this, [this] { setzeThema(); });
    }

    QWidget *ansicht() override { return m_insel; }

    void setzeInhalt(const QJsonObject &inhalt) override
    {
        const QJsonArray gruppen = inhalt[QStringLiteral("gruppen")].toArray();
        try {
            if (const QJsonArray a = aufbau(gruppen); a != m_aufbau) {
                baue(gruppen);
                m_aufbau = a;
            }
            for (const QJsonValue &gv : gruppen) {
                const QJsonObject g = gv.toObject();
                setzeText(QStringLiteral("g_") + g[QStringLiteral("id")].toString(), g[QStringLiteral("fuss")].toString());
                for (const QJsonValue &f : g[QStringLiteral("felder")].toArray())
                    setzeWert(f.toObject());
            }
        } catch (const winrt::hresult_error &e) {
            qWarning("Formular fehlgeschlagen (0x%08x): %s", static_cast<unsigned>(e.code().value), qPrintable(qs(e.message())));
        }
    }

    // Echte Maus- und Tastatureingabe: prüft auch, dass Qt die Tasten an die Insel weiterreicht.
    bool probeTippen(const QString &text) override
    {
        for (auto it = m_werte.cbegin(); it != m_werte.cend(); ++it) {
            const auto t = finde<ctl::TextBox>(QStringLiteral("f_") + it.key());
            if (!t || it.key() != QLatin1String("f0"))
                continue;
            const auto punkt = t.TransformToVisual(m_wurzel).TransformPoint(
                {static_cast<float>(t.ActualWidth() / 2), static_cast<float>(t.ActualHeight() / 2)});
            const double f = m_insel->devicePixelRatioF();
            POINT ort{static_cast<LONG>(punkt.X * f), static_cast<LONG>(punkt.Y * f)};
            ClientToScreen(reinterpret_cast<HWND>(m_insel->winId()), &ort);
            SetCursorPos(ort.x, ort.y);
            std::vector<INPUT> e;
            auto maus = [&e](DWORD art) {
                INPUT i{};
                i.type = INPUT_MOUSE;
                i.mi.dwFlags = art;
                e.push_back(i);
            };
            auto taste = [&e](WORD vk, WORD zeichen, bool hoch) {
                INPUT i{};
                i.type = INPUT_KEYBOARD;
                i.ki.wVk = vk;
                i.ki.wScan = zeichen;
                i.ki.dwFlags = (vk ? 0 : KEYEVENTF_UNICODE) | (hoch ? KEYEVENTF_KEYUP : 0);
                e.push_back(i);
            };
            maus(MOUSEEVENTF_LEFTDOWN);
            maus(MOUSEEVENTF_LEFTUP);
            taste(VK_CONTROL, 0, false);
            taste('A', 0, false);
            taste('A', 0, true);
            taste(VK_CONTROL, 0, true);
            for (const QChar c : text) {
                taste(0, c.unicode(), false);
                taste(0, c.unicode(), true);
            }
            return SendInput(static_cast<UINT>(e.size()), e.data(), sizeof(INPUT)) == e.size();
        }
        return false;
    }

private:
    void setzeThema() { m_wurzel.RequestedTheme(dunkelModus() ? xaml::ElementTheme::Dark : xaml::ElementTheme::Light); }

    template<class T> T finde(const QString &name) const
    {
        return m_seite ? m_seite.FindName(hs(name)).try_as<T>() : T{nullptr};
    }

    void setzeText(const QString &name, const QString &text)
    {
        if (auto t = finde<ctl::TextBlock>(name)) {
            t.Text(hs(text));
            t.Visibility(text.isEmpty() ? xaml::Visibility::Collapsed : xaml::Visibility::Visible);
        }
    }

    // XAML meldet auch gesetzte Werte, Text sogar verspätet: Nur Abweichungen zählen als Eingabe.
    void melde(const QString &id, const QString &wert)
    {
        if (m_werte.value(id) == wert)
            return;
        m_werte[id] = wert;
        ++m_offen[id];
        QTimer::singleShot(0, this, [this, id, wert] {
            --m_offen[id];
            emit geaendert(id, wert);
        });
    }

    void baue(const QJsonArray &gruppen)
    {
        m_wurzel.Children().Clear();
        m_werte.clear();
        m_seite = xaml::Markup::XamlReader::Load(hs(xamlSeite(gruppen))).as<ctl::ScrollViewer>();
        for (const QJsonValue &gv : gruppen)
            for (const QJsonValue &fv : gv.toObject()[QStringLiteral("felder")].toArray())
                verbinde(fv.toObject());
        m_wurzel.Children().Append(m_seite);
    }

    void verbinde(const QJsonObject &f)
    {
        const QString id = f[QStringLiteral("id")].toString(), name = QStringLiteral("f_") + id;
        if (auto e = finde<ctl::Control>(name)) {
            e.GotFocus([this, id](auto &&, auto &&) { QTimer::singleShot(0, this, [this, id] { emit betreten(id); }); });
            e.LostFocus([this, id](auto &&, auto &&) { QTimer::singleShot(0, this, [this, id] { emit verlassen(id); }); });
        }
        if (auto t = finde<ctl::TextBox>(name)) {
            t.TextChanged([this, id](winrt::Windows::Foundation::IInspectable const &s, auto &&) {
                melde(id, qs(s.as<ctl::TextBox>().Text()));
            });
        } else if (auto d = finde<ctl::CalendarDatePicker>(name)) {
            d.DateChanged([this, id](ctl::CalendarDatePicker const &s, auto &&) {
                if (const auto z = s.Date())
                    melde(id, tag(z.Value()).toString(Qt::ISODate));
            });
        } else if (auto z = finde<ctl::TimePicker>(name)) {
            z.SelectedTimeChanged([this, id](ctl::TimePicker const &s, auto &&) {
                if (const auto t = s.SelectedTime())
                    melde(id, QTime(0, 0).addSecs(static_cast<int>(std::chrono::duration_cast<std::chrono::seconds>(t.Value()).count()))
                                  .toString(QStringLiteral("HH:mm")));
            });
        } else if (auto k = finde<ctl::ToggleSwitch>(name)) {
            k.Toggled([this, id](winrt::Windows::Foundation::IInspectable const &s, auto &&) {
                melde(id, s.as<ctl::ToggleSwitch>().IsOn() ? QStringLiteral("1") : QStringLiteral("0"));
            });
        } else if (auto c = finde<ctl::ComboBox>(name)) {
            for (const QJsonValue &ov : f[QStringLiteral("optionen")].toArray()) {
                ctl::ComboBoxItem i;
                i.Content(winrt::box_value(hs(ov.toObject()[QStringLiteral("titel")].toString())));
                i.Tag(winrt::box_value(hs(ov.toObject()[QStringLiteral("wert")].toString())));
                c.Items().Append(i);
            }
            c.SelectionChanged([this, id](winrt::Windows::Foundation::IInspectable const &s, auto &&) {
                if (const auto i = s.as<ctl::ComboBox>().SelectedItem().try_as<ctl::ComboBoxItem>())
                    melde(id, qs(winrt::unbox_value_or<winrt::hstring>(i.Tag(), L"")));
            });
        } else if (auto b = finde<ctl::Button>(name)) {
            b.Click([this, id](auto &&, auto &&) { QTimer::singleShot(0, this, [this, id] { emit gedrueckt(id); }); });
        }
    }

    void setzeWert(const QJsonObject &f)
    {
        const QString id = f[QStringLiteral("id")].toString(), name = QStringLiteral("f_") + id;
        const QString wert = f[QStringLiteral("wert")].toString();
        if (auto e = finde<ctl::Control>(name))
            e.IsEnabled(f[QStringLiteral("aktiv")].toBool());
        if (m_offen.value(id) > 0)
            return;
        if (auto d = finde<ctl::CalendarDatePicker>(name)) {
            // Vor MinDate setzen: Ein Wert unterhalb der Grenze würde sonst als Eingabe gemeldet.
            const QDate t = QDate::fromString(wert, Qt::ISODate);
            const QDate ab = QDate::fromString(f[QStringLiteral("platzhalter")].toString(), Qt::ISODate);
            m_werte[id] = wert;
            d.MinDate(zeitpunkt(QDate(2000, 1, 2)));
            if (t.isValid())
                d.Date(zeitpunkt(t));
            else
                d.Date(nullptr);
            if (ab.isValid())
                d.MinDate(zeitpunkt(ab));
            return;
        }
        if (m_werte.contains(id) && m_werte.value(id) == wert)
            return;
        m_werte[id] = wert;
        if (auto t = finde<ctl::TextBox>(name)) {
            t.Text(hs(wert));
        } else if (auto z = finde<ctl::TimePicker>(name)) {
            const QTime t = QTime::fromString(wert, QStringLiteral("HH:mm"));
            if (t.isValid())
                z.SelectedTime(winrt::Windows::Foundation::TimeSpan(std::chrono::seconds(QTime(0, 0).secsTo(t))));
            else
                z.SelectedTime(nullptr);
        } else if (auto k = finde<ctl::ToggleSwitch>(name)) {
            k.IsOn(wert == QLatin1String("1"));
        } else if (auto c = finde<ctl::ComboBox>(name)) {
            for (const auto &i : c.Items())
                if (qs(winrt::unbox_value_or<winrt::hstring>(i.as<ctl::ComboBoxItem>().Tag(), L"")) == wert)
                    c.SelectedItem(i);
        } else if (auto b = finde<ctl::Button>(name)) {
            b.Content(winrt::box_value(hs(wert)));
        } else {
            setzeText(name, wert);
        }
    }

    Insel *m_insel = nullptr;
    ctl::Grid m_wurzel{nullptr};
    ctl::ScrollViewer m_seite{nullptr};
    QJsonArray m_aufbau;
    QHash<QString, QString> m_werte;
    QHash<QString, int> m_offen;
};

} // namespace

NativFormular *NativFormular::erzeuge(QWidget *eltern)
{
    if (QGuiApplication::platformName() != QLatin1String("windows")
        || QCoreApplication::arguments().contains(QStringLiteral("--selbsttest"))
        || qEnvironmentVariable("TANZTURNIER_OPTIK") == QLatin1String("qt") || !winuiBereit())
        return nullptr;
    return new FormularWin(eltern);
}

} // namespace tz
