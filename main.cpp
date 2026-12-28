#include <glib.h>

#include <QApplication>
#include <QSystemTrayIcon>
#include <QMenu>
#include <QString>

#include "CxxPtr/GlibPtr.h"

#include "RtStreaming/GstRtStreaming/LibGst.h"

#include "Constants.h"
#include "Log.h"
#include "Config.h"
#include "Theme.h"
#include "AppContext.h"


namespace
{
    void RefreshTrayMenu(
        const Config& config,
        AppContext* context,
        QMenu* menu,
        const std::function<void ()>& quit) noexcept
    {
        if(!menu->isEmpty())
            return;

        QAction* manageAction = menu->addAction(
            Theme::icon("camera-video"),
            QObject::tr("%1 Control...").arg(APPLICATION_SHORT_NAME));
        QObject::connect(
            manageAction,
            &QAction::triggered, qApp,
            [context] () {
                MainDialog::Show(context);
            });

        menu->addSeparator();

        QAction* quitAction = menu->addAction(
            Theme::icon("log-out"),
            QObject::tr("Quit"));
        QObject::connect(quitAction, &QAction::triggered, qApp, quit);
    }
}

int main(int argc, char *argv[])
{
#if Q_OS_WINDOWS
    HANDLE hSingleAppMutex = CreateMutex(
        nullptr,
        TRUE,
        TEXT(APPLICATION_ID));
    std::unique_ptr<HANDLE, decltype(&CloseHandle)> mutexAutoClose(hSingleAppMutex, CloseHandle);
    if(GetLastError() == ERROR_ALREADY_EXISTS)
        return -1;
#endif

    g_set_prgname(APPLICATION_ID);

    LibGst libGst;

    QApplication app(argc, argv);
    app.setQuitOnLastWindowClosed(false);
    QApplication::setWindowIcon(Theme::icon("camera-video"));
    //QApplication::setDesktopFileName(APPLICATION_ID);
    QApplication::setApplicationName(APPLICATION_SHORT_NAME);
    //QApplication::setApplicationDisplayName(APPLICATION_NAME);

    Config config;

    if(!LoadAppConfig(&config))
        return -1;

    if(config.clientId.empty()) {
       config.clientId = std::string("cs.") + g_uuid_string_random();
       SaveAppConfig(config);
    }

    if(!QSystemTrayIcon::isSystemTrayAvailable())
        return -1;

    AppContext appContext = {
        .streamer = Streamer(config.clientId, config.credentials)
    };

    QSystemTrayIcon trayIcon(Theme::icon("camera-video"));

    QObject::connect(&appContext.streamer, &Streamer::agentCredentialsUpdated,
        &app, [&config] (const Streamer::AgentCredentials& credentials) {
            config.credentials = credentials;
            SaveAppConfig(config);
        });
    QObject::connect(&appContext.streamer, &Streamer::onStreamerActivated,
        &app, [&appContext, &app, &trayIcon] () {
            trayIcon.setIcon(Theme::icon("camera-video-on"));
        });
    QObject::connect(&appContext.streamer, &Streamer::onStreamerDeactivated,
        &app, [&appContext, &app, &trayIcon] () {
            trayIcon.setIcon(Theme::icon("camera-video"));
            if(appContext.terminating)
                app.quit();
        });

    auto quit = [&app, &appContext, &trayIcon] () {
        trayIcon.hide();

        appContext.terminating = true;

        if(appContext.mainDialog)
            appContext.mainDialog->close();

        if(appContext.streamer.streamerActivated()) {
            appContext.streamer.deactivateStreamer();
        } else {
            app.quit();
        }
    };

    QMenu trayMenu;
    RefreshTrayMenu(config, &appContext, &trayMenu, quit);
    QObject::connect(
        &trayMenu,
        &QMenu::aboutToShow,
        [config, appContext = &appContext, &trayMenu, &quit] () {
            RefreshTrayMenu(config, appContext, &trayMenu, quit);
        });

    trayIcon.setContextMenu(&trayMenu);
    QObject::connect(
        &trayIcon,
        &QSystemTrayIcon::activated,
        [appContext = &appContext] () {
            MainDialog::Show(appContext);
        });
    trayIcon.show();

#ifndef QT_NO_DEBUG
    MainDialog::Show(&appContext);
#endif

    return app.exec();
}
