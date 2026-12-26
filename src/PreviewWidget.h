#pragma once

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
    void runJavaScript(const QString &script);
    void requestScrollPosition();
    void setScrollPosition(qreal fraction);
    void printToPdf(const QString &filePath);
    QString selectedText() const;

signals:
    void checkboxToggled(int index);
    void scrollPositionChanged(qreal fraction);
    void textDoubleClicked(const QString &text);
    void pdfExportFinished(bool success);

protected:
    void resizeEvent(QResizeEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private:
    void initWebView();

    Preferences *m_prefs;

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
