#include <QApplication>
#include <QIcon>
#include <QTextStream>
#include "CliOptions.h"
#include "MainWindow.h"
#include "Preferences.h"

#ifdef Q_OS_WIN
#include <windows.h>
#include <shobjidl.h>
#include <cstdio>
static void attachParentConsoleIfNeeded()
{
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hOut == nullptr || hOut == INVALID_HANDLE_VALUE) {
        if (AttachConsole(ATTACH_PARENT_PROCESS)) {
            FILE *fp = nullptr;
            freopen_s(&fp, "CONOUT$", "w", stdout);
            freopen_s(&fp, "CONOUT$", "w", stderr);
        }
    }
}
#endif

int main(int argc, char *argv[])
{
    // Force the linker to include Qt resources from the static library.
    Q_INIT_RESOURCE(windown3000);

#ifdef Q_OS_WIN
    // Ensure Windows taskbar pins/groups LgnReader cleanly with its embedded .ico resource.
    SetCurrentProcessExplicitAppUserModelID(L"LegionFactory.LgnReader");
#endif

    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("LgnReader"));
    app.setApplicationVersion(QStringLiteral("0.2.0"));
    app.setOrganizationName(QStringLiteral("LegionFactory"));
    app.setOrganizationDomain(QStringLiteral("legion-factory.dev"));

    // Provide multi-size .ico + high-res .png so both title bar and taskbar look sharp.
    QIcon appIcon(QStringLiteral(":/icons/lgnreader.ico"));
    if (appIcon.isNull())
        appIcon = QIcon(QStringLiteral(":/icons/lgnreader.png"));
    app.setWindowIcon(appIcon);

    // Use Fusion style consistently so themed window chrome renders cleanly in dark and light themes.
    app.setStyle(QStringLiteral("Fusion"));

    CliOptions opts = Cli::parseArgs(app.arguments());

    if (!opts.errorMessage.isEmpty()) {
#ifdef Q_OS_WIN
        attachParentConsoleIfNeeded();
#endif
        QTextStream err(stderr);
        err << "Error: " << opts.errorMessage << "\n";
        return 1;
    }

    if (opts.showHelp) {
#ifdef Q_OS_WIN
        attachParentConsoleIfNeeded();
#endif
        QTextStream out(stdout);
        out << opts.helpText;
        return 0;
    }

    if (opts.showVersion) {
#ifdef Q_OS_WIN
        attachParentConsoleIfNeeded();
#endif
        QTextStream out(stdout);
        out << app.applicationName() << " " << app.applicationVersion() << "\n";
        return 0;
    }

    if (opts.checkConfig) {
#ifdef Q_OS_WIN
        attachParentConsoleIfNeeded();
#endif
        ConfigCheckResult res = Cli::checkConfig();
        QTextStream out(res.ok ? stdout : stderr);
        out << res.formatReport();
        return res.ok ? 0 : 1;
    }

    MainWindow window;
    window.resize(1200, 800);
    window.applyLaunchTheme(opts.theme);
    window.applyLaunchMode(opts.mode);
    window.applyLaunchMinimal(opts.minimal);
    window.show();

    if (!opts.filePath.isEmpty()) {
        window.openFile(opts.filePath);
        if (opts.line > 0)
            window.goToLine(opts.line);
    }

    return app.exec();
}
