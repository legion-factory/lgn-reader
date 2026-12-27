#include "PreviewWidget.h"
#include "Preferences.h"

#include <QDesktopServices>
#include <QHideEvent>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPalette>
#include <QPointer>
#include <QResizeEvent>
#include <QShowEvent>
#include <QUrl>
#include <QUrlQuery>
#include <QVBoxLayout>

#ifdef WINDOWN_USE_WEBVIEW2
#include <WebView2.h>
#else
#include <QWebEngineView>
#include <QWebEnginePage>
#endif

QString PreviewWidget::jsStringLiteral(const QString &text)
{
    QJsonArray arr;
    arr.append(text);
    const QByteArray json = QJsonDocument(arr).toJson(QJsonDocument::Compact);
    // ["..."] -> "..."
    return QString::fromUtf8(json.mid(1, json.size() - 2));
}

QString PreviewWidget::extractContentHtml(const QString &html) const
{
    const QString open = QStringLiteral("<div id=\"lgn-content\">");
    const int start = html.indexOf(open);
    if (start < 0)
        return html;
    const int contentStart = start + open.size();
    const int end = html.indexOf(QStringLiteral("</div>"), contentStart);
    // Prefer the wrapper close that sits immediately before </body> scripts.
    const int bodyEnd = html.lastIndexOf(QStringLiteral("</body>"));
    int close = html.lastIndexOf(QStringLiteral("</div>"), bodyEnd > 0 ? bodyEnd : html.size());
    if (close < contentStart)
        close = end;
    if (close < contentStart)
        return html.mid(contentStart);
    return html.mid(contentStart, close - contentStart);
}

void PreviewWidget::handleCustomUrl(const QUrl &url)
{
    if (url.scheme() == QStringLiteral("x-windown-checkbox") &&
        url.host() == QStringLiteral("toggle")) {
        emit checkboxToggled(url.path().mid(1).toInt());
        return;
    }
    if (url.scheme() == QStringLiteral("x-windown-scroll")) {
        bool ok = false;
        const qreal fraction = url.path().mid(1).toDouble(&ok);
        if (ok) {
            m_scrollFraction = fraction;
            emit scrollPositionChanged(fraction);
        }
        return;
    }
    if (url.scheme() == QStringLiteral("x-windown-navigate")) {
        QString payload = QUrl::fromPercentEncoding(url.path().mid(1).toUtf8());
        const QUrlQuery query(url);
        const QString pos = query.queryItemValue(QStringLiteral("pos"));
        if (!pos.isEmpty())
            payload += QChar(0x1F) + pos;
        if (!payload.isEmpty())
            emit textDoubleClicked(payload);
    }
}

void PreviewWidget::setStyleKey(const QString &key)
{
    if (m_styleKey != key) {
        m_styleKey = key;
        m_pageReady = false;
    }
}

void PreviewWidget::setPreviewBackground(const QColor &color)
{
    if (color.isValid())
        m_background = color;
    applyBackground();
}

void PreviewWidget::applyBackground()
{
    setAutoFillBackground(true);
    QPalette pal = palette();
    pal.setColor(QPalette::Window, m_background);
    pal.setColor(QPalette::Base, m_background);
    setPalette(pal);
    setStyleSheet(QStringLiteral("background-color: %1;").arg(m_background.name()));

#ifdef WINDOWN_USE_WEBVIEW2
    if (m_controller) {
        Microsoft::WRL::ComPtr<ICoreWebView2Controller2> controller2;
        if (SUCCEEDED(m_controller.As(&controller2)) && controller2) {
            COREWEBVIEW2_COLOR c;
            c.A = 255;
            c.R = static_cast<BYTE>(m_background.red());
            c.G = static_cast<BYTE>(m_background.green());
            c.B = static_cast<BYTE>(m_background.blue());
            controller2->put_DefaultBackgroundColor(c);
        }
    }
#else
    if (m_webView && m_webView->page())
        m_webView->page()->setBackgroundColor(m_background);
#endif
}

void PreviewWidget::restoreScrollAfterLoad()
{
    setScrollPosition(m_scrollFraction);
}

#ifdef WINDOWN_USE_WEBVIEW2
// =========================================================================
// WebView2 implementation (Windows)
// =========================================================================
#include <QGuiApplication>
#include <windows.h>

PreviewWidget::PreviewWidget(Preferences *prefs, QWidget *parent)
    : QWidget(parent)
    , m_prefs(prefs)
{
    setAttribute(Qt::WA_NativeWindow, true);
    applyBackground();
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

                            guard->applyBackground();

                            RECT bounds;
                            GetClientRect(guard->m_hwnd, &bounds);
                            guard->m_controller->put_Bounds(bounds);
                            guard->m_controller->put_IsVisible(guard->isVisible() ? TRUE : FALSE);

                            const wchar_t *bridgeScript =
                                L"document.addEventListener('selectionchange', function() {"
                                L"  var s = window.getSelection ? window.getSelection().toString() : '';"
                                L"  window.chrome.webview.postMessage(JSON.stringify({type: 'selection', text: s}));"
                                L"});"
                                L"document.addEventListener('dblclick', function() {"
                                L"  var s = window.getSelection ? window.getSelection().toString().trim() : '';"
                                L"  if (s) window.chrome.webview.postMessage(JSON.stringify({type: 'dblclick', text: s}));"
                                L"});"
                                L"window.addEventListener('scroll', function() {"
                                L"  var maxS = document.documentElement.scrollHeight - document.documentElement.clientHeight;"
                                L"  var pos = maxS > 0 ? document.documentElement.scrollTop / maxS : 0;"
                                L"  window.chrome.webview.postMessage(JSON.stringify({type: 'scroll', position: pos}));"
                                L"}, {passive: true});";
                            guard->m_webview->AddScriptToExecuteOnDocumentCreated(bridgeScript, nullptr);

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
                                                    guard->m_scrollFraction =
                                                        obj.value(QStringLiteral("position")).toDouble();
                                                    emit guard->scrollPositionChanged(guard->m_scrollFraction);
                                                }
                                            }
                                        }
                                        return S_OK;
                                    }).Get(), nullptr);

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

                                        if (url.startsWith(QStringLiteral("x-windown-checkbox://")) ||
                                            url.startsWith(QStringLiteral("x-windown-scroll://")) ||
                                            url.startsWith(QStringLiteral("x-windown-navigate://"))) {
                                            args->put_Cancel(TRUE);
                                            guard->handleCustomUrl(QUrl(url));
                                        } else if (url.startsWith(QStringLiteral("http://")) ||
                                                   url.startsWith(QStringLiteral("https://"))) {
                                            args->put_Cancel(TRUE);
                                            QDesktopServices::openUrl(QUrl(url));
                                        }
                                        return S_OK;
                                    }).Get(), nullptr);

                            guard->m_webview->add_NavigationCompleted(
                                Microsoft::WRL::Callback<ICoreWebView2NavigationCompletedEventHandler>(
                                    [guard](ICoreWebView2 *, ICoreWebView2NavigationCompletedEventArgs *) -> HRESULT {
                                        if (!guard)
                                            return S_OK;
                                        guard->m_pageReady = true;
                                        guard->restoreScrollAfterLoad();
                                        emit guard->loadFinished();
                                        return S_OK;
                                    }).Get(), nullptr);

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

void PreviewWidget::loadFullPage(const QString &html, const QUrl &)
{
    m_pageReady = false;
    if (m_webview) {
        m_webview->NavigateToString(html.toStdWString().c_str());
    } else {
        m_pendingHtml = html;
        m_hasPendingHtml = true;
    }
}

void PreviewWidget::patchContent(const QString &html)
{
    const QString content = extractContentHtml(html);
    const QString script = QStringLiteral(
        "(function(inner){"
        "  var y = window.pageYOffset || document.documentElement.scrollTop || 0;"
        "  var cur = document.getElementById('lgn-content');"
        "  if (!cur) return false;"
        "  cur.innerHTML = inner;"
        "  if (window.lgnRefreshPreview) window.lgnRefreshPreview();"
        "  window.scrollTo(0, y);"
        "  return true;"
        "})(%1)").arg(jsStringLiteral(content));
    runJavaScript(script);
}

void PreviewWidget::setHtml(const QString &html, const QUrl &baseUrl)
{
    m_selectedText.clear();
    m_lastHtml = html;
    applyBackground();
    if (m_pageReady && m_webview) {
        patchContent(html);
    } else {
        loadFullPage(html, baseUrl);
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
    m_scrollFraction = fraction;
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
    void customUrlRequested(const QUrl &url);

protected:
    bool acceptNavigationRequest(const QUrl &url, NavigationType type, bool isMainFrame) override
    {
        Q_UNUSED(type);
        Q_UNUSED(isMainFrame);
        if (url.scheme() == QStringLiteral("x-windown-checkbox") ||
            url.scheme() == QStringLiteral("x-windown-scroll") ||
            url.scheme() == QStringLiteral("x-windown-navigate")) {
            emit customUrlRequested(url);
            return false;
        }
        if (url.scheme() == QStringLiteral("http") ||
            url.scheme() == QStringLiteral("https") ||
            url.scheme() == QStringLiteral("mailto")) {
            if (type == NavigationTypeLinkClicked || url.scheme() != QStringLiteral("mailto")) {
                if (url.scheme() == QStringLiteral("http") ||
                    url.scheme() == QStringLiteral("https") ||
                    url.scheme() == QStringLiteral("mailto")) {
                    QDesktopServices::openUrl(url);
                    return false;
                }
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
    settings->setAttribute(QWebEngineSettings::ScrollAnimatorEnabled, true);

    layout->addWidget(m_webView);
    applyBackground();

    connect(page, &PreviewPage::customUrlRequested,
            this, &PreviewWidget::handleCustomUrl);

    connect(m_webView, &QWebEngineView::loadFinished, this, [this](bool) {
        m_pageReady = true;
        restoreScrollAfterLoad();
        emit loadFinished();
    });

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

void PreviewWidget::loadFullPage(const QString &html, const QUrl &baseUrl)
{
    m_pageReady = false;
    m_webView->setHtml(html, baseUrl);
}

void PreviewWidget::patchContent(const QString &html)
{
    const QString content = extractContentHtml(html);
    const QString script = QStringLiteral(
        "(function(inner){"
        "  var y = window.pageYOffset || document.documentElement.scrollTop || 0;"
        "  var cur = document.getElementById('lgn-content');"
        "  if (!cur) return false;"
        "  cur.innerHTML = inner;"
        "  if (window.lgnRefreshPreview) window.lgnRefreshPreview();"
        "  window.scrollTo(0, y);"
        "  return true;"
        "})(%1)").arg(jsStringLiteral(content));
    runJavaScript(script);
}

void PreviewWidget::setHtml(const QString &html, const QUrl &baseUrl)
{
    m_lastHtml = html;
    applyBackground();
    if (m_pageReady && m_webView) {
        patchContent(html);
    } else {
        loadFullPage(html, baseUrl);
    }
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
            m_scrollFraction = result.toReal();
            emit scrollPositionChanged(m_scrollFraction);
        });
}

void PreviewWidget::setScrollPosition(qreal fraction)
{
    m_scrollFraction = fraction;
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
