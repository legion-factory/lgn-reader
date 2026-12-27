#pragma once

#include <QColor>
#include <QString>
#include <QUrl>
#include <QWidget>

class Preferences;

#ifdef WINDOWN_USE_WEBVIEW2
#include <windows.h>
#include <wrl.h>
struct ICoreWebView2;
struct ICoreWebView2Controller;
#else
class QWebEngineView;
#endif

/// HTML preview pane wrapping either WebView2 (Windows lightweight) or QWebEngineView.
class PreviewWidget : public QWidget
{
    Q_OBJECT

public:
    explicit PreviewWidget(Preferences *prefs, QWidget *parent = nullptr);
    ~PreviewWidget() override;

    void setHtml(const QString &html, const QUrl &baseUrl = QUrl());
    void setStyleKey(const QString &key);
    void setPreviewBackground(const QColor &color);
    void runJavaScript(const QString &script);
    void requestScrollPosition();
    void setScrollPosition(qreal fraction);
    qreal scrollPosition() const { return m_scrollFraction; }
    void printToPdf(const QString &filePath);
    QString selectedText() const;

signals:
    void checkboxToggled(int index);
    void scrollPositionChanged(qreal fraction);
    void textDoubleClicked(const QString &text);
    void pdfExportFinished(bool success);
    void loadFinished();

protected:
    void resizeEvent(QResizeEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private:
    void initWebView();
    void applyBackground();
    void loadFullPage(const QString &html, const QUrl &baseUrl);
    void patchContent(const QString &html);
    QString extractContentHtml(const QString &html) const;
    static QString jsStringLiteral(const QString &text);
    void handleCustomUrl(const QUrl &url);
    void restoreScrollAfterLoad();

    Preferences *m_prefs;
    QString m_styleKey;
    QString m_lastHtml;
    QColor m_background{Qt::white};
    qreal m_scrollFraction = 0.0;
    bool m_pageReady = false;
    bool m_pendingPatch = false;

#ifdef WINDOWN_USE_WEBVIEW2
    HWND m_hwnd = nullptr;
    Microsoft::WRL::ComPtr<ICoreWebView2Controller> m_controller;
    Microsoft::WRL::ComPtr<ICoreWebView2> m_webview;
    QString m_pendingHtml;
    bool m_hasPendingHtml = false;
    QString m_selectedText;
#else
    QWebEngineView *m_webView = nullptr;
#endif
};
