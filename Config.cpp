#include "Config.h"

#include <algorithm>

#include <sys/stat.h>
#include <glib.h>
#include <libconfig.h>

#include "CxxPtr/libconfigDestroy.h"
#include "CxxPtr/GlibPtr.h"
#include "Helpers/ConfigHelpers.h"

#include "Constants.h"
#include "Log.h"


namespace
{
    constexpr std::string AppConfigFileName()
    {
        return std::string(APPLICATION_SHORT_NAME) + ".app.conf";
    }

    std::optional<std::string> AppConfigPath()
    {
        const std::deque<std::string> configDirs = ::ConfigDirs();
        if(!configDirs.empty())
            return *configDirs.rbegin() + G_DIR_SEPARATOR + AppConfigFileName();

        return {};
    }
}

bool LoadAppConfig(Config* appConfig) noexcept
{
    const std::optional<std::string> appConfigPath = AppConfigPath();
    if(!appConfigPath.has_value()) {
        assert(false);
        return false;
    }

    if(!g_file_test(appConfigPath.value().c_str(), G_FILE_TEST_IS_REGULAR))
        return true;

    config_t config;
    config_init(&config);
    ConfigDestroy autoConfigDestroy(&config);

    Log()->info("Reading config from \"{}\"...", appConfigPath.value());

    if(!config_read_file(&config, appConfigPath->c_str())) {
        Log()->error("Failed to load config. {}. {}:{}",
            config_error_text(&config),
            appConfigPath.value(),
            config_error_line(&config));
        return false;
    }

    const char* clientId = nullptr;
    if(CONFIG_TRUE == config_lookup_string(&config, "client-id", &clientId))
        appConfig->clientId = clientId;

    const char* agentId = nullptr;
    config_lookup_string(&config, "agent-id", &agentId);

    const char* accessToken = nullptr;
    config_lookup_string(&config, "access-token", &accessToken);

    if(agentId || accessToken) {
        appConfig->credentials = Streamer::AgentCredentials {
            .agentId = agentId ? std::string(agentId) : std::string(),
            .accessToken = accessToken ? std::string(accessToken) : std::string()
        };
    }

    return true;
}

bool SaveAppConfig(const Config& appConfig) noexcept
{
    const std::optional<std::string>& targetPath = AppConfigPath();
    if(!targetPath)
        return false;

    Log()->info("Writing config to \"{}\"...", *targetPath);

    GCharPtr targetDir(g_path_get_dirname(targetPath.value().c_str()));
    if(g_mkdir_with_parents(targetDir.get(), S_IRWXU | S_IRWXG) < 0) {
        Log()->error(
            "Failed to create directory \"{}\"for config",
            targetDir.get());
        return false;
    }

    config_t config;
    config_init(&config);
    ConfigDestroy autoConfigDestroy(&config);

    config_setting_t* root = config_root_setting(&config);

    config_setting_t* clientId = config_setting_add(root, "client-id", CONFIG_TYPE_STRING);
    assert(!appConfig.clientId.empty());
    config_setting_set_string(clientId, appConfig.clientId.c_str());

    if(appConfig.credentials.has_value()) {
        config_setting_t* agentId = config_setting_add(root, "agent-id", CONFIG_TYPE_STRING);
        config_setting_set_string(agentId, appConfig.credentials->agentId.c_str());

        config_setting_t* accessToken = config_setting_add(root, "access-token", CONFIG_TYPE_STRING);
        config_setting_set_string(accessToken, appConfig.credentials->accessToken.c_str());
    }

    if(!config_write_file(&config, targetPath->c_str())) {
        Log()->error("Failed to save config. {}. {}:{}",
            config_error_text(&config),
            *targetPath,
            config_error_line(&config));
    };

    return true;
}
