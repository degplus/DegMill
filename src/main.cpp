// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include <QApplication>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QFileOpenEvent>
#include <QIcon>
#include <QLibraryInfo>
#include <QMessageBox>
#include <QPointer>
#include <QStyleFactory>
#include <QTimer>
#include <QTranslator>
#include <clocale>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include "core/AppSettings.hpp"
#include "core/BrandInfo.hpp"
#include "core/StartupFileHelper.hpp"
#include "ui/MainWindow.hpp"
#include "ui/SplashScreen.hpp"
#include <QThread>

namespace {

/// Handles macOS Finder QFileOpenEvent during startup and while the app is running.
class StartupFileOpenFilter final : public QObject {
public:
    explicit StartupFileOpenFilter(QObject* parent = nullptr) : QObject(parent) {}

    void attachMainWindow(degmill::ui::MainWindow* window) { m_mainWindow = window; }
    [[nodiscard]] QString takePendingFile() {
        QString out = m_pendingFile;
        m_pendingFile.clear();
        return out;
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        if (event && event->type() == QEvent::FileOpen) {
            auto* fileEvent = static_cast<QFileOpenEvent*>(event);
            const QString filePath = fileEvent->file();
            if (!filePath.isEmpty()) {
                if (m_mainWindow) {
                    QPointer<degmill::ui::MainWindow> target(m_mainWindow);
                    QTimer::singleShot(0, target, [target, filePath]() {
                        if (target) {
                            target->openFileFromShell(filePath, true);
                        }
                    });
                } else {
                    m_pendingFile = filePath;
                }
            }
            return true;
        }
        return QObject::eventFilter(watched, event);
    }

private:
    QPointer<degmill::ui::MainWindow> m_mainWindow;
    QString m_pendingFile;
};

} // namespace

int main(int argc, char* argv[]) {
    // Sanitize fontconfig cache: broken symlinks pointing to mismatched cache formats (e.g. cache-12)
    // cause FcCharSetHasChar in libfontconfig to dereference invalid pointers and crash (SIGSEGV).
    try {
        const char* homeDir = std::getenv("HOME");
        if (homeDir) {
            std::filesystem::path fcCacheDir = std::filesystem::path(homeDir) / ".cache" / "fontconfig";
            if (std::filesystem::exists(fcCacheDir) && std::filesystem::is_directory(fcCacheDir)) {
                for (const auto& entry : std::filesystem::directory_iterator(fcCacheDir)) {
                    if (entry.is_symlink()) {
                        std::error_code ec;
                        std::filesystem::remove(entry.path(), ec);
                    }
                }
            }
        }
    } catch (...) {
        // Non-fatal safety guard
    }
    // On Linux systems running Wayland (e.g. Ubuntu 24.04 GNOME), Qt's Wayland QPA restricts
    // global mouse tracking and window positioning, which impairs QDockWidget drag-and-drop.
    // Defaulting to xcb (via Xwayland) restores robust docking behavior if not overridden.
    if (!qEnvironmentVariableIsSet("QT_QPA_PLATFORM")) {
        const char* sessionType = std::getenv("XDG_SESSION_TYPE");
        const char* waylandDisplay = std::getenv("WAYLAND_DISPLAY");
        const char* x11Display = std::getenv("DISPLAY");
        if (((sessionType && std::string(sessionType) == "wayland") || (waylandDisplay && waylandDisplay[0] != '\0'))
            && (x11Display && x11Display[0] != '\0')) {
            qputenv("QT_QPA_PLATFORM", "xcb");
        }
    }

    QApplication app(argc, argv);

    // Keep C/POSIX numeric formatting strict (dot decimal '.') regardless of system/UI language
    std::setlocale(LC_NUMERIC, "C");

    // Application metadata
    QApplication::setApplicationName(QString::fromLatin1(degmill::core::BrandInfo::kAppName));
    QApplication::setApplicationDisplayName(QString::fromLatin1(degmill::core::BrandInfo::kAppName));
    QApplication::setApplicationVersion(QString::fromLatin1(degmill::core::BrandInfo::kVersion));
    QApplication::setOrganizationName(QString::fromLatin1(degmill::core::BrandInfo::kOrgName));
    QGuiApplication::setDesktopFileName(QString::fromLatin1(degmill::core::BrandInfo::kDesktopId));

    // Load user preferences and install Qt Linguist translators before creating any UI
    degmill::core::AppSettings::instance().load();
    const QString langCode = degmill::core::AppSettings::instance().data().languageCode;
    QTranslator qtTranslator;
    QTranslator appTranslator;
    if (!langCode.isEmpty() && langCode != QStringLiteral("en_US")) {
        const QString qtTransPath = QLibraryInfo::path(QLibraryInfo::TranslationsPath);
        if (qtTranslator.load(QStringLiteral("qtbase_") + langCode, qtTransPath)) {
            app.installTranslator(&qtTranslator);
        }
        if (appTranslator.load(QStringLiteral(":/translations/degmill_%1.qm").arg(langCode))) {
            app.installTranslator(&appTranslator);
        }
    }

    // Official DegMill "D" window & desktop icon (exclusively transparent, no background box)
    QIcon appIcon;
    QPixmap masterPix(QStringLiteral(":/branding/degmill_symbol_transp.png"));
    if (masterPix.isNull()) {
        masterPix.load(QStringLiteral("src/logo/degmill_symbol_transp.png"));
    }
    if (!masterPix.isNull()) {
        for (int s : {16, 24, 32, 48, 64, 128, 256}) {
            appIcon.addPixmap(masterPix.scaled(s, s, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        }
    }
    if (appIcon.isNull()) {
        appIcon = QIcon(QStringLiteral(":/branding/degmill_symbol_transp.png"));
    }
    QApplication::setWindowIcon(appIcon);

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QCoreApplication::translate("main", "DegMill - Lightweight 2.5D/3D Artistic CAD/CAM software"));
    parser.addHelpOption();
    QCommandLineOption versionOpt(
        {QStringLiteral("v"), QStringLiteral("version")},
        QCoreApplication::translate("main", "Displays version and license information."));
    parser.addOption(versionOpt);
    parser.addPositionalArgument(
        QStringLiteral("file"),
        QCoreApplication::translate("main", "Optional project or vector file to open (.deg, .art, .dxf, .svg)."),
        QStringLiteral("[file]"));
    parser.process(app);
    if (parser.isSet(versionOpt)) {
        std::printf("%s %s\n"
                    "Copyright (C) 2026 %s\n"
                    "License GPLv3+: GNU GPL version 3 or later <https://gnu.org/licenses/gpl.html>\n"
                    "This is free software: you are free to change and redistribute it.\n"
                    "There is NO WARRANTY, to the extent permitted by law.\n",
                    degmill::core::BrandInfo::kAppName,
                    degmill::core::BrandInfo::kVersion,
                    degmill::core::BrandInfo::kAuthorName);
        return 0;
    }

    StartupFileOpenFilter fileOpenFilter(&app);
    app.installEventFilter(&fileOpenFilter);

    QString cliFileError;
    QString initialFilePath = degmill::core::resolveStartupProjectPath(parser.positionalArguments(), &cliFileError);

    // Apply clean modern dark style compatible with legacy systems
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));

    QPalette darkPalette;
    darkPalette.setColor(QPalette::Window, QColor(45, 45, 45));
    darkPalette.setColor(QPalette::WindowText, QColor(220, 220, 220));
    darkPalette.setColor(QPalette::Base, QColor(30, 30, 30));
    darkPalette.setColor(QPalette::AlternateBase, QColor(45, 45, 45));
    darkPalette.setColor(QPalette::ToolTipBase, QColor(220, 220, 220));
    darkPalette.setColor(QPalette::ToolTipText, QColor(220, 220, 220));
    darkPalette.setColor(QPalette::Text, QColor(220, 220, 220));
    darkPalette.setColor(QPalette::Button, QColor(50, 50, 50));
    darkPalette.setColor(QPalette::ButtonText, QColor(220, 220, 220));
    darkPalette.setColor(QPalette::BrightText, Qt::red);
    darkPalette.setColor(QPalette::Link, QColor(42, 130, 218));
    darkPalette.setColor(QPalette::Highlight, QColor(42, 130, 218));
    darkPalette.setColor(QPalette::HighlightedText, Qt::white);
    app.setPalette(darkPalette);

    degmill::ui::SplashScreen splash;
    splash.show();
    app.processEvents();

    splash.setProgress(15, QCoreApplication::translate("main", "Loading fonts and system configurations..."));
    QThread::msleep(150);

    splash.setProgress(35, QCoreApplication::translate("main", "Loading Tool Database and Post-Processors..."));
    QThread::msleep(180);

    splash.setProgress(55, QCoreApplication::translate("main", "Initializing 2D CAD Geometry Engine..."));
    QThread::msleep(180);

    splash.setProgress(75, QCoreApplication::translate("main", "Initializing 3D Viewport and Relief Simulation..."));
    degmill::ui::MainWindow mainWindow;
    app.processEvents();
    QThread::msleep(180);

    splash.setProgress(90, QCoreApplication::translate("main", "Restoring workspace and dock layouts..."));
    QThread::msleep(150);

    splash.setProgress(100, QCoreApplication::translate("main", "Starting DegMill..."));
    QThread::msleep(120);

    mainWindow.show();
    splash.finish(&mainWindow);
    fileOpenFilter.attachMainWindow(&mainWindow);

    if (initialFilePath.isEmpty()) {
        const QString finderPending = fileOpenFilter.takePendingFile();
        if (!finderPending.isEmpty()) {
            initialFilePath = degmill::core::resolveStartupProjectPath(finderPending, &cliFileError);
        }
    }

    if (!initialFilePath.isEmpty()) {
        mainWindow.setSuppressStartupRecovery(true);
        QPointer<degmill::ui::MainWindow> target(&mainWindow);
        QTimer::singleShot(0, target, [target, initialFilePath]() {
            if (target) {
                target->openFileFromShell(initialFilePath, false);
            }
        });
    } else if (!cliFileError.isEmpty()) {
        QPointer<degmill::ui::MainWindow> target(&mainWindow);
        QTimer::singleShot(0, target, [target, cliFileError]() {
            if (target) {
                QMessageBox::warning(target, QCoreApplication::translate("main", "Open Project"), cliFileError);
            }
        });
    }

    return app.exec();
}
