// Windows: Seitenleiste als WinUI-3-NavigationView (XAML-Insel im Qt-Fenster)
// mit Mica-Hintergrund. WinRT-Köpfe vor Qt, wegen gleichnamiger Makros.
#include <windows.h>
#undef GetCurrentTime
#include <dwmapi.h>

#include <winrt/Microsoft.UI.Content.h>
#include <winrt/Microsoft.UI.Dispatching.h>
#include <winrt/Microsoft.UI.Interop.h>
#include <winrt/Microsoft.UI.Xaml.Controls.Primitives.h>
#include <winrt/Microsoft.UI.Xaml.Controls.h>
#include <winrt/Microsoft.UI.Xaml.Hosting.h>
#include <winrt/Microsoft.UI.Xaml.Input.h>
#include <winrt/Microsoft.UI.Xaml.Markup.h>
#include <winrt/Microsoft.UI.Xaml.Media.h>
#include <winrt/Microsoft.UI.Xaml.XamlTypeInfo.h>
#include <winrt/Microsoft.UI.Xaml.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Graphics.h>
#include <winrt/Windows.UI.Xaml.Interop.h>

#include <Microsoft.UI.Dispatching.Interop.h>

#include "nativrahmen.h"

#include "systemfarben.h"

#include <QAbstractNativeEventFilter>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QHash>
#include <QJsonArray>
#include <QLoggingCategory>
#include <QMainWindow>
#include <QResizeEvent>
#include <QTimer>
#include <QWidget>

namespace xaml = winrt::Microsoft::UI::Xaml;
namespace ctl = winrt::Microsoft::UI::Xaml::Controls;

namespace tz {

namespace {

Q_LOGGING_CATEGORY(kRahmen, "tanzturnier.rahmen", QtInfoMsg)

winrt::hstring hs(const QString &s)
{
    return winrt::hstring(std::wstring_view(reinterpret_cast<const wchar_t *>(s.utf16()), static_cast<size_t>(s.size())));
}

QString qs(const winrt::hstring &s)
{
    return QString::fromWCharArray(s.c_str(), static_cast<qsizetype>(s.size()));
}

// XAML braucht ein Application-Objekt, das die Typen der Steuerelemente kennt.
struct XamlAnwendung : xaml::ApplicationT<XamlAnwendung, xaml::Markup::IXamlMetadataProvider> {
    xaml::Markup::IXamlType GetXamlType(winrt::Windows::UI::Xaml::Interop::TypeName const &t) { return m_typen.GetXamlType(t); }
    xaml::Markup::IXamlType GetXamlType(winrt::hstring const &name) { return m_typen.GetXamlType(name); }
    winrt::com_array<xaml::Markup::XmlnsDefinition> GetXmlnsDefinitions() { return m_typen.GetXmlnsDefinitions(); }

private:
    xaml::XamlTypeInfo::XamlControlsXamlMetaDataProvider m_typen;
};

// Tastatur und Fokus der XAML-Insel: Nachrichten zuerst dem Content-System zeigen.
class Vorfilter final : public QAbstractNativeEventFilter {
public:
    bool nativeEventFilter(const QByteArray &art, void *nachricht, qintptr *) override
    {
        return art == "windows_generic_MSG" && ContentPreTranslateMessage(static_cast<const MSG *>(nachricht));
    }
};

// Symbolnamen der Navigation (SF Symbols) -> Zeichen in „Segoe Fluent Icons“.
wchar_t glyphe(const QString &symbol)
{
    static const QHash<QString, wchar_t> tabelle{
        {QStringLiteral("calendar"), L'\xE787'},
        {QStringLiteral("trophy"), L'\xE7C1'},
        {QStringLiteral("square.dashed"), L'\xE740'},
        {QStringLiteral("checklist"), L'\xE9D5'},
        {QStringLiteral("person.badge.key"), L'\xE7EF'},
        {QStringLiteral("rectangle.3.group"), L'\xF0E2'},
        {QStringLiteral("person.2"), L'\xE716'},
        {QStringLiteral("circle"), L'\xEA3A'},
        {QStringLiteral("circle.inset.filled"), L'\xECCB'},
        {QStringLiteral("checkmark.circle.fill"), L'\xEC61'},
        {QStringLiteral("xmark.circle"), L'\xEA39'},
        {QStringLiteral("macwindow"), L'\xE737'},
    };
    return tabelle.value(symbol, L'\xE7C3');
}

class Leiste final : public QWidget {
public:
    explicit Leiste(QWidget *eltern) : QWidget(eltern)
    {
        setAttribute(Qt::WA_NativeWindow);
        setAttribute(Qt::WA_DontCreateNativeAncestors);
        setMinimumWidth(220);
        setMaximumWidth(380);
    }
    std::function<void()> groesse;

protected:
    void resizeEvent(QResizeEvent *e) override
    {
        QWidget::resizeEvent(e);
        if (groesse)
            groesse();
    }
    void showEvent(QShowEvent *e) override
    {
        QWidget::showEvent(e);
        if (groesse)
            groesse();
    }
};

class RahmenWin final : public NativRahmen {
public:
    explicit RahmenWin(QMainWindow *fenster) : NativRahmen(fenster), m_fenster(fenster)
    {
        m_schlange = winrt::Microsoft::UI::Dispatching::DispatcherQueueController::CreateOnCurrentThread();
        qCDebug(kRahmen, "Schlange bereit");
        m_anwendung = winrt::make<XamlAnwendung>();
        qCDebug(kRahmen, "Anwendung bereit");
        m_xaml = xaml::Hosting::WindowsXamlManager::InitializeForCurrentThread();
        qCDebug(kRahmen, "XAML bereit");
        m_anwendung.Resources().MergedDictionaries().Append(ctl::XamlControlsResources());

        qCDebug(kRahmen, "Ressourcen bereit");
        m_leiste = new Leiste(fenster);
        m_nav = ctl::NavigationView();
        m_nav.PaneDisplayMode(ctl::NavigationViewPaneDisplayMode::Left);
        m_nav.IsSettingsVisible(false);
        m_nav.IsBackButtonVisible(ctl::NavigationViewBackButtonVisible::Collapsed);
        m_nav.IsPaneToggleButtonVisible(false);
        ctl::AutoSuggestBox suche;
        suche.PlaceholderText(L"Turniere suchen");
        suche.QueryIcon(ctl::SymbolIcon(ctl::Symbol::Find));
        suche.TextChanged([this](ctl::AutoSuggestBox const &b, auto &&) {
            const QString t = qs(b.Text());
            QTimer::singleShot(0, this, [this, t] { emit gesucht(t); });
        });
        m_nav.AutoSuggestBox(suche);
        m_nav.ItemInvoked([this](auto &&, ctl::NavigationViewItemInvokedEventArgs const &a) {
            if (const auto i = a.InvokedItemContainer()) {
                const QString id = qs(winrt::unbox_value_or<winrt::hstring>(i.Tag(), L""));
                // Erst nach dem XAML-Ereignis: Das Hauptfenster baut die Liste sofort neu.
                QTimer::singleShot(0, this, [this, id] { emit gewaehlt(id); });
            }
        });
        qCDebug(kRahmen, "Navigation bereit");
        m_leiste->groesse = [this] { passeAn(); };
        QCoreApplication::instance()->installNativeEventFilter(&m_vorfilter);
        setzeThema();
        connect(Farbschema::instanz(), &Farbschema::geaendert, this, [this] { setzeThema(); });
    }

    ~RahmenWin() override
    {
        QCoreApplication::instance()->removeNativeEventFilter(&m_vorfilter);
        m_leiste->groesse = {};
        if (m_insel)
            m_insel.Close();
    }

    QWidget *seitenleiste() override { return m_leiste; }

    void setzeStand(const QJsonObject &stand) override
    {
        const QString auswahl = stand[QStringLiteral("auswahl")].toString();
        const QJsonArray abschnitte = stand[QStringLiteral("abschnitte")].toArray();
        if (abschnitte != m_abschnitte) {
            m_abschnitte = abschnitte;
            baueListe();
        }
        m_nav.PaneTitle(hs(stand[QStringLiteral("titel")].toString()));
        m_nav.SelectedItem(m_zeilen.contains(auswahl) ? winrt::Windows::Foundation::IInspectable(m_zeilen.value(auswahl))
                                                      : nullptr);
    }

    void richteFensterEin() override
    {
        if (!m_insel)
            legeInselAn();
        setzeThema();
        passeAn();
    }

private:
    // Erst wenn das Fenster steht: Die Insel hängt am endgültigen Fensterhandle.
    void legeInselAn()
    {
        try {
            const HWND h = reinterpret_cast<HWND>(m_leiste->winId());
            xaml::Hosting::DesktopWindowXamlSource insel;
            qCDebug(kRahmen, "Insel angelegt");
            insel.Initialize(winrt::Microsoft::UI::GetWindowIdFromWindow(h));
            qCDebug(kRahmen, "Insel verbunden");
            insel.Content(m_nav);
            qCDebug(kRahmen, "Inhalt gesetzt");
            // Mica erst mit Inhalt: vorher greift XAML auf eine leere Wurzel zu.
            insel.SystemBackdrop(xaml::Media::MicaBackdrop());
            qCDebug(kRahmen, "Mica gesetzt");
            m_insel = insel;
        } catch (const winrt::hresult_error &e) {
            qWarning("WinUI-Insel fehlgeschlagen (0x%08x): %s", static_cast<unsigned>(e.code().value),
                     qPrintable(qs(e.message())));
        }
    }

    void passeAn()
    {
        if (!m_insel)
            return;
        const qreal f = m_leiste->devicePixelRatioF();
        const int w = qRound(m_leiste->width() * f), h = qRound(m_leiste->height() * f);
        m_insel.SiteBridge().MoveAndResize({0, 0, w, h});
        m_insel.SiteBridge().Show();
        m_nav.OpenPaneLength(m_leiste->width());
    }

    void setzeThema()
    {
        const bool dunkel = dunkelModus();
        m_nav.RequestedTheme(dunkel ? xaml::ElementTheme::Dark : xaml::ElementTheme::Light);
        // Titelleiste in der Grundfarbe von Mica, ohne Kante zum Inhalt.
        const HWND h = reinterpret_cast<HWND>(m_fenster->winId());
        const BOOL an = dunkel;
        const COLORREF grund = dunkel ? RGB(0x20, 0x20, 0x20) : RGB(0xF3, 0xF3, 0xF3);
        DwmSetWindowAttribute(h, DWMWA_USE_IMMERSIVE_DARK_MODE, &an, sizeof an);
        DwmSetWindowAttribute(h, DWMWA_CAPTION_COLOR, &grund, sizeof grund);
    }

    void baueListe()
    {
        m_zeilen.clear();
        auto ziel = m_nav.MenuItems();
        ziel.Clear();
        for (const QJsonValue &av : std::as_const(m_abschnitte)) {
            const QJsonObject a = av.toObject();
            ctl::NavigationViewItemHeader kopf;
            kopf.Content(winrt::box_value(hs(a[QStringLiteral("titel")].toString())));
            ziel.Append(kopf);
            for (const QJsonValue &ev : a[QStringLiteral("eintraege")].toArray()) {
                const QJsonObject e = ev.toObject();
                const QString id = e[QStringLiteral("id")].toString();
                const QString titel = e[QStringLiteral("titel")].toString();
                const QString zusatz = e[QStringLiteral("zusatz")].toString();
                ctl::NavigationViewItem zeile;
                zeile.Tag(winrt::box_value(hs(id)));
                zeile.Content(winrt::box_value(hs(zusatz.isEmpty() ? titel : titel + QStringLiteral("  ·  ") + zusatz)));
                ctl::ToolTipService::SetToolTip(zeile, winrt::box_value(hs(titel)));
                ctl::FontIcon symbol;
                symbol.Glyph(winrt::hstring(std::wstring(1, glyphe(e[QStringLiteral("symbol")].toString()))));
                zeile.Icon(symbol);
                zeile.DoubleTapped([this, id](auto &&, auto &&) {
                    QTimer::singleShot(0, this, [this, id] { emit geoeffnet(id); });
                });
                ziel.Append(zeile);
                m_zeilen.insert(id, zeile);
            }
        }
    }

    QMainWindow *m_fenster;
    Leiste *m_leiste = nullptr;
    Vorfilter m_vorfilter;
    winrt::Microsoft::UI::Dispatching::DispatcherQueueController m_schlange{nullptr};
    xaml::Application m_anwendung{nullptr};
    xaml::Hosting::WindowsXamlManager m_xaml{nullptr};
    xaml::Hosting::DesktopWindowXamlSource m_insel{nullptr};
    ctl::NavigationView m_nav{nullptr};
    QHash<QString, ctl::NavigationViewItem> m_zeilen;
    QJsonArray m_abschnitte;
};

} // namespace

NativRahmen *NativRahmen::erzeuge(QMainWindow *fenster)
{
    if (QGuiApplication::platformName() != QLatin1String("windows")
        || QCoreApplication::arguments().contains(QStringLiteral("--selbsttest"))
        || qEnvironmentVariable("TANZTURNIER_OPTIK") == QLatin1String("qt"))
        return nullptr;
    try {
        return new RahmenWin(fenster);
    } catch (const winrt::hresult_error &e) {
        // Laufzeit fehlt oder Windows zu alt: Die Qt-Navigation bleibt nutzbar.
        qWarning("WinUI nicht verfügbar (0x%08x): %s", static_cast<unsigned>(e.code().value),
                 qPrintable(qs(e.message())));
        return nullptr;
    }
}

} // namespace tz
