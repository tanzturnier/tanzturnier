#include "winui.h"

#include <QAbstractNativeEventFilter>
#include <QCoreApplication>
#include <QEvent>
#include <QResizeEvent>
#include <QTimer>

namespace tz {

Q_LOGGING_CATEGORY(kRahmen, "tanzturnier.rahmen", QtInfoMsg)

namespace {

// XAML braucht ein Application-Objekt, das die Typen der Steuerelemente kennt.
struct XamlAnwendung : xaml::ApplicationT<XamlAnwendung, xaml::Markup::IXamlMetadataProvider> {
    xaml::Markup::IXamlType GetXamlType(winrt::Windows::UI::Xaml::Interop::TypeName const &t) { return m_typen.GetXamlType(t); }
    xaml::Markup::IXamlType GetXamlType(winrt::hstring const &name) { return m_typen.GetXamlType(name); }
    winrt::com_array<xaml::Markup::XmlnsDefinition> GetXmlnsDefinitions() { return m_typen.GetXmlnsDefinitions(); }

private:
    xaml::XamlTypeInfo::XamlControlsXamlMetaDataProvider m_typen;
};

// Tastatur und Fokus der XAML-Inseln: Nachrichten zuerst dem Content-System zeigen.
class Vorfilter final : public QAbstractNativeEventFilter {
public:
    bool nativeEventFilter(const QByteArray &art, void *nachricht, qintptr *) override
    {
        return art == "windows_generic_MSG" && ContentPreTranslateMessage(static_cast<const MSG *>(nachricht));
    }
};

struct Laufzeit {
    winrt::Microsoft::UI::Dispatching::DispatcherQueueController schlange{nullptr};
    xaml::Application anwendung{nullptr};
    xaml::Hosting::WindowsXamlManager xaml{nullptr};
    Vorfilter vorfilter;
};

} // namespace

bool winuiBereit()
{
    static bool versucht = false;
    static Laufzeit *l = nullptr; // bis zum Programmende: XAML lässt sich nicht neu starten
    if (versucht)
        return l;
    versucht = true;
    try {
        auto *neu = new Laufzeit;
        neu->schlange = winrt::Microsoft::UI::Dispatching::DispatcherQueueController::CreateOnCurrentThread();
        qCDebug(kRahmen, "Schlange bereit");
        neu->anwendung = winrt::make<XamlAnwendung>();
        qCDebug(kRahmen, "Anwendung bereit");
        neu->xaml = xaml::Hosting::WindowsXamlManager::InitializeForCurrentThread();
        qCDebug(kRahmen, "XAML bereit");
        neu->anwendung.Resources().MergedDictionaries().Append(ctl::XamlControlsResources());
        qCDebug(kRahmen, "Ressourcen bereit");
        QCoreApplication::instance()->installNativeEventFilter(&neu->vorfilter);
        l = neu;
    } catch (const winrt::hresult_error &e) {
        qWarning("WinUI nicht verfügbar (0x%08x): %s", static_cast<unsigned>(e.code().value),
                 qPrintable(qs(e.message())));
    }
    return l;
}

Insel::Insel(const xaml::UIElement &inhalt, QWidget *eltern) : QWidget(eltern), m_inhalt(inhalt)
{
    setAttribute(Qt::WA_NativeWindow);
    setAttribute(Qt::WA_DontCreateNativeAncestors);
}

Insel::~Insel()
{
    if (m_quelle)
        m_quelle.Close();
}

bool Insel::event(QEvent *e)
{
    // Qt legt das Fenster neu an (Umhängen): Die alte Insel hängt am alten Handle.
    if (e->type() == QEvent::WinIdChange && m_quelle && reinterpret_cast<HWND>(internalWinId()) != m_handle) {
        m_quelle.Close();
        m_quelle = nullptr;
        if (isVisible())
            QTimer::singleShot(0, this, [this] { lege(); });
    }
    return QWidget::event(e);
}

void Insel::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    QTimer::singleShot(0, this, [this] { lege(); });
}

void Insel::resizeEvent(QResizeEvent *e)
{
    QWidget::resizeEvent(e);
    passeAn();
}

void Insel::lege()
{
    if (!m_quelle && isVisible()) {
        try {
            m_handle = reinterpret_cast<HWND>(winId());
            xaml::Hosting::DesktopWindowXamlSource quelle;
            qCDebug(kRahmen, "Insel angelegt");
            quelle.Initialize(winrt::Microsoft::UI::GetWindowIdFromWindow(m_handle));
            qCDebug(kRahmen, "Insel verbunden");
            quelle.Content(m_inhalt);
            qCDebug(kRahmen, "Inhalt gesetzt");
            // Mica erst mit Inhalt: vorher greift XAML auf eine leere Wurzel zu.
            quelle.SystemBackdrop(xaml::Media::MicaBackdrop());
            qCDebug(kRahmen, "Mica gesetzt");
            m_quelle = quelle;
        } catch (const winrt::hresult_error &e) {
            qWarning("WinUI-Insel fehlgeschlagen (0x%08x): %s", static_cast<unsigned>(e.code().value),
                     qPrintable(qs(e.message())));
        }
    }
    passeAn();
}

void Insel::passeAn()
{
    if (!m_quelle)
        return;
    const qreal f = devicePixelRatioF();
    m_quelle.SiteBridge().MoveAndResize({0, 0, qRound(width() * f), qRound(height() * f)});
    m_quelle.SiteBridge().Show();
}

} // namespace tz
