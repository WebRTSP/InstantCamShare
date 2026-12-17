#include <glib.h>

#include <QApplication>
#include <QSystemTrayIcon>
#include <QMenu>
#include <QString>

#include <libconfig.h>

#include "CxxPtr/GlibPtr.h"
#include "CxxPtr/libconfigDestroy.h"

#include "Helpers/ConfigHelpers.h"

#include "Constants.h"
#include "Log.h"
#include "Config.h"
#include "Theme.h"
#include "AppContext.h"


namespace
{
    void LoadConfig(
        Config* loadedConfig,
        const Config* appConfig,
        const std::string& configFile) noexcept
    {
        if(!g_file_test(configFile.c_str(),  G_FILE_TEST_IS_REGULAR)) {
            Log()->info("Config \"{}\" not found", configFile);
            return;
        }

        config_t config;
        config_init(&config);
        ConfigDestroy autoConfigDestroy(&config);

        Log()->info("Loading config \"{}\"", configFile);
        if(!config_read_file(&config, configFile.c_str())) {
            Log()->error("Fail load config. {}. {}:{}",
                config_error_text(&config),
                configFile,
                config_error_line(&config));
            return;
        }

        int logLevel = 0;
        if(CONFIG_TRUE == config_lookup_int(&config, "log-level", &logLevel)) {
            if(logLevel > 0) {
                loadedConfig->logLevel =
                    static_cast<spdlog::level::level_enum>(
                        spdlog::level::critical - std::min<int>(logLevel, spdlog::level::critical));
            }
        }
    }

    bool LoadConfig(Config* config) noexcept
    {
        const std::deque<std::string> configDirs = ::ConfigDirs();
        if(configDirs.empty())
            return false;

        Config loadedConfig = *config;

        if(const auto& appConfigPath = AppConfigPath()) {
            LoadConfig(
                &loadedConfig,
                nullptr,
                *appConfigPath);
        }

        bool success = true;

        if(success)
            *config = loadedConfig;

        return success;
    }

    void RefreshTrayMenu(
        const Config& config,
        AppContext* context,
        QMenu* menu) noexcept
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
        QObject::connect(quitAction, &QAction::triggered, qApp, &QApplication::quit);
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

    Config config;

    if(!LoadConfig(&config))
        return -1;

    QApplication app(argc, argv);
    app.setQuitOnLastWindowClosed(false);
    app.setWindowIcon(Theme::icon("camera-video"));

    if(!QSystemTrayIcon::isSystemTrayAvailable())
        return -1;

    AppContext context;

    QMenu trayMenu;
    RefreshTrayMenu(config, &context, &trayMenu);
    QObject::connect(
        &trayMenu,
        &QMenu::aboutToShow,
        [config, context = &context, &trayMenu] () {
            RefreshTrayMenu(config, context, &trayMenu);
        });

    QSystemTrayIcon trayIcon(Theme::icon("camera-video"));
    trayIcon.setContextMenu(&trayMenu);
    QObject::connect(
        &trayIcon,
        &QSystemTrayIcon::activated,
        [context = &context] () {
            MainDialog::Show(context);
        });
    trayIcon.show();

    return app.exec();
}
