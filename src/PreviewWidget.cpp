#include "PreviewWidget.h"
#include "Preferences.h"

#include <QDesktopServices>
#include <QHideEvent>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <QResizeEvent>
#include <QShowEvent>
#include <QUrl>
#include <QVBoxLayout>

#ifdef WINDOWN_USE_WEBVIEW2
// =========================================================================
// WebView2 implementation (Windows)
// =========================================================================
#include <WebView2.h>
#include <QGuiApplication>
#include <windows.h>

PreviewWidget::PreviewWidget(Preferences *prefs, QWidget *parent)
    : QWidget(parent)
    , m_prefs(prefs)
{
    setAttribute(Qt::WA_NativeWindow, true);
    // Skip WebView2 HWND initialization under headless offscreen CI test platform.
    if (QGuiApplication::platformName().compare(QStringLiteral("offscreen"), Qt::CaseInsensitive) != 0) {
        initWebView();
    }
}

PreviewWidget::~PreviewWidget()
{
    if (m_controller) {
        m_controller->Close();
        m_controller.Reset();
    }
    m_webview.Reset();
}

void PreviewWidget::initWebView()
{
    m_hwnd = reinterpret_cast<HWND>(winId());
    if (!m_hwnd)
        return;

    QPointer<PreviewWidget> guard(this);
    CreateCoreWebView2EnvironmentWithOptions(nullptr, nullptr, nullptr,
        Microsoft::WRL::Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
            [guard](HRESULT hr, ICoreWebView2Environment *env) -> HRESULT {
                if (FAILED(hr) || !env || !guard)
                    return S_OK;
                env->CreateCoreWebView2Controller(guard->m_hwnd,
                    Microsoft::WRL::Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
                        [guard](HRESULT hrCtrl, ICoreWebView2Controller *controller) -> HRESULT {
                            if (FAILED(hrCtrl) || !controller || !guard)
                                return S_OK;
                            guard->m_controller = controller;
                            controller->get_CoreWebView2(&guard->m_webview);
                            if (!guard->m_webview)
                                return S_OK;

                            // Match current widget bounds and visibility
                            RECT bounds;
                            GetClientRect(guard->m_hwnd, &bounds);
                            guard->m_controller->put_Bounds(bounds);
                            guard->m_controller->put_IsVisible(guard->isVisible() ? TRUE : FALSE);

                            // Inject selection tracking & double-click bridge on every document
                            const wchar_t *bridgeScript =
                                L"document.addEventListener('selectionchange', function() {"
                                L"  var s = window.getSelection ? window.getSelection().toString() : '';"
                                L"  window.chrome.webview.postMessage(JSON.stringify({type: 'selection', text: s}));"
                                L"});"
                                L"document.addEventListener('dblclick', function() {"
                                L"  var s = window.getSelection ? window.getSelection().toString().trim() : '';"
                                L"  if (s) window.chrome.webview.postMessage(JSON.stringify({type: 'dblclick', text: s}));"
                                L"});";
                            guard->m_webview->AddScriptToExecuteOnDocumentCreated(bridgeScript, nullptr);

                            // Handle messages from JS (scroll sync, selection, double-click)
                            guard->m_webview->add_WebMessageReceived(
                                Microsoft::WRL::Callback<ICoreWebView2WebMessageReceivedEventHandler>(
                                    [guard](ICoreWebView2 *, ICoreWebView2WebMessageReceivedEventArgs *args) -> HRESULT {
                                        if (!guard || !args)
                                            return S_OK;
                                        LPWSTR raw = nullptr;
                                        if (SUCCEEDED(args->TryGetWebMessageAsString(&raw)) && raw) {
                                            QString msg = QString::fromWCharArray(raw);
                                            CoTaskMemFree(raw);
                                            QJsonDocument doc = QJsonDocument::fromJson(msg.toUtf8());
                                            if (doc.isObject()) {
                                                QJsonObject obj = doc.object();
                                                const QString type = obj.value(QStringLiteral("type")).toString();
                                                if (type == QStringLiteral("selection")) {
                                                    guard->m_selectedText = obj.value(QStringLiteral("text")).toString();
                                                } else if (type == QStringLiteral("dblclick")) {
                                                    const QString t = obj.value(QStringLiteral("text")).toString();
                                                    if (!t.isEmpty())
                                                        emit guard->textDoubleClicked(t);
                                                } else if (type == QStringLiteral("scroll")) {
                                                    emit guard->scrollPositionChanged(
                                                        obj.value(QStringLiteral("position")).toDouble());
                                                }
                                            }
                                        }
                                        return S_OK;
                                    }).Get(), nullptr);

                            // Handle navigation for checkbox toggles and external http(s) links
                            guard->m_webview->add_NavigationStarting(
                                Microsoft::WRL::Callback<ICoreWebView2NavigationStartingEventHandler>(
                                    [guard](ICoreWebView2 *, ICoreWebView2NavigationStartingEventArgs *args) -> HRESULT {
                                        if (!guard || !args)
                                            return S_OK;
                                        LPWSTR uri = nullptr;
                                        if (FAILED(args->get_Uri(&uri)) || !uri)
                                            return S_OK;
                                        QString url = QString::fromWCharArray(uri);
                                        CoTaskMemFree(uri);

                                        if (url.startsWith(QStringLiteral("x-windown-checkbox://toggle/"))) {
                                            args->put_Cancel(TRUE);
                                            int idx = url.mid(28).toInt();
                                            emit guard->checkboxToggled(idx);
                                        } else if (url.startsWith(QStringLiteral("http://")) ||
                                                   url.startsWith(QStringLiteral("https://"))) {
                                            args->put_Cancel(TRUE);
                                            QDesktopServices::openUrl(QUrl(url));
                                        }
                                        return S_OK;
                                    }).Get(), nullptr);

                            // Flush any HTML queued while WebView2 was initializing
                            if (guard->m_hasPendingHtml) {
                                guard->m_hasPendingHtml = false;
                                guard->m_webview->NavigateToString(
                                    guard->m_pendingHtml.toStdWString().c_str());
                            }

                            return S_OK;
                        }).Get());
                return S_OK;
            }).Get());
}

void PreviewWidget::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    if (m_controller && m_hwnd) {
        RECT bounds;
        GetClientRect(m_hwnd, &bounds);
        m_controller->put_Bounds(bounds);
    }
}

void PreviewWidget::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    if (m_controller) {
        m_controller->put_IsVisible(TRUE);
        if (m_hwnd) {
            RECT bounds;
            GetClientRect(m_hwnd, &bounds);
            m_controller->put_Bounds(bounds);
        }
    }
}

void PreviewWidget::hideEvent(QHideEvent *event)
{
    QWidget::hideEvent(event);
    if (m_controller)
        m_controller->put_IsVisible(FALSE);
}

void PreviewWidget::setHtml(const QString &html, const QUrl &)
{
    m_selectedText.clear();
    if (m_webview) {
        m_webview->NavigateToString(html.toStdWString().c_str());
    } else {
        m_pendingHtml = html;
        m_hasPendingHtml = true;
    }
}

void PreviewWidget::runJavaScript(const QString &script)
{
    if (m_webview)
        m_webview->ExecuteScript(script.toStdWString().c_str(), nullptr);
}

void PreviewWidget::requestScrollPosition()
{
    runJavaScript(QStringLiteral(
        "var maxS = document.documentElement.scrollHeight - document.documentElement.clientHeight;"
        "var pos = maxS > 0 ? document.documentElement.scrollTop / maxS : 0;"
        "window.chrome.webview.postMessage(JSON.stringify({type: 'scroll', position: pos}));"));
}

void PreviewWidget::setScrollPosition(qreal fraction)
{
    runJavaScript(QStringLiteral(
        "var maxS = document.documentElement.scrollHeight - document.documentElement.clientHeight;"
        "if (maxS > 0) document.documentElement.scrollTop = %1 * maxS;")
        .arg(fraction));
}

void PreviewWidget::printToPdf(const QString &filePath)
{
    if (!m_webview) {
        emit pdfExportFinished(false);
        return;
    }
    Microsoft::WRL::ComPtr<ICoreWebView2_7> webview7;
    if (SUCCEEDED(m_webview.As(&webview7)) && webview7) {
        QPointer<PreviewWidget> guard(this);
        webview7->PrintToPdf(filePath.toStdWString().c_str(), nullptr,
            Microsoft::WRL::Callback<ICoreWebView2PrintToPdfCompletedHandler>(
                [guard](HRESULT hr, BOOL success) -> HRESULT {
                    if (guard)
                        emit guard->pdfExportFinished(SUCCEEDED(hr) && success);
                    return S_OK;
                }).Get());
    } else {
        emit pdfExportFinished(false);
    }
}

QString PreviewWidget::selectedText() const
{
    return m_selectedText;
}

#else
// =========================================================================
// QWebEngineView implementation (cross-platform fallback)
// =========================================================================
#include <QWebEngineView>
#include <QWebEnginePage>
#include <QWebEngineSettings>
#include <QPageLayout>
#include <QPageSize>

class PreviewPage : public QWebEnginePage
{
    Q_OBJECT
public:
    using QWebEnginePage::QWebEnginePage;

signals:
    void checkboxToggled(int index);

protected:
    bool acceptNavigationRequest(const QUrl &url, NavigationType type, bool isMainFrame) override
    {
        if (url.scheme() == QStringLiteral("x-windown-checkbox")) {
            if (url.host() == QStringLiteral("toggle")) {
                int idx = url.path().mid(1).toInt();
                emit checkboxToggled(idx);
            }
            return false;
        }
        if (type == NavigationTypeLinkClicked) {
            if (url.scheme() == QStringLiteral("http") ||
                url.scheme() == QStringLiteral("https") ||
                url.scheme() == QStringLiteral("mailto")) {
                QDesktopServices::openUrl(url);
                return false;
            }
        }
        return QWebEnginePage::acceptNavigationRequest(url, type, isMainFrame);
    }
};

PreviewWidget::PreviewWidget(Preferences *prefs, QWidget *parent)
    : QWidget(parent)
    , m_prefs(prefs)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);

    m_webView = new QWebEngineView(this);
    auto *page = new PreviewPage(m_webView);
    m_webView->setPage(page);

    auto *settings = m_webView->settings();
    settings->setAttribute(QWebEngineSettings::JavascriptEnabled, true);
    settings->setAttribute(QWebEngineSettings::LocalContentCanAccessRemoteUrls, true);
    settings->setAttribute(QWebEngineSettings::LocalContentCanAccessFileUrls, true);

    layout->addWidget(m_webView);

    connect(page, &PreviewPage::checkboxToggled,
            this, &PreviewWidget::checkboxToggled);

    connect(m_webView, &QWebEngineView::urlChanged, this, [this](const QUrl &url) {
        if (url.scheme() == QStringLiteral("http") || url.scheme() == QStringLiteral("https")) {
            QDesktopServices::openUrl(url);
            m_webView->stop();
        }
    });

    initWebView();
}

PreviewWidget::~PreviewWidget() = default;

void PreviewWidget::initWebView() {}

#include "PreviewWidget.moc"

void PreviewWidget::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
}

void PreviewWidget::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
}

void PreviewWidget::hideEvent(QHideEvent *event)
{
    QWidget::hideEvent(event);
}

void PreviewWidget::setHtml(const QString &html, const QUrl &baseUrl)
{
    m_webView->setHtml(html, baseUrl);
}

void PreviewWidget::runJavaScript(const QString &script)
{
    m_webView->page()->runJavaScript(script);
}

void PreviewWidget::requestScrollPosition()
{
    m_webView->page()->runJavaScript(
        QStringLiteral(
            "document.documentElement.scrollTop / "
            "(document.documentElement.scrollHeight - document.documentElement.clientHeight)"),
        [this](const QVariant &result) {
            emit scrollPositionChanged(result.toReal());
        });
}

void PreviewWidget::setScrollPosition(qreal fraction)
{
    runJavaScript(QStringLiteral(
        "document.documentElement.scrollTop = %1 * "
        "(document.documentElement.scrollHeight - document.documentElement.clientHeight);")
        .arg(fraction));
}

void PreviewWidget::printToPdf(const QString &filePath)
{
    m_webView->page()->printToPdf(filePath, QPageLayout(
        QPageSize(QPageSize::A4), QPageLayout::Portrait, QMarginsF(15, 15, 15, 15)));
    connect(m_webView->page(), &QWebEnginePage::pdfPrintingFinished,
            this, [this](const QString &, bool success) {
                emit pdfExportFinished(success);
            });
}

QString PreviewWidget::selectedText() const
{
    return m_webView ? m_webView->selectedText() : QString();
}

#endif // WINDOWN_USE_WEBVIEW2
