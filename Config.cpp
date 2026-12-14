#include "Config.h"

#include <algorithm>

#include <libconfig.h>

#include "CxxPtr/libconfigDestroy.h"
#include "Helpers/ConfigHelpers.h"

#include "Constants.h"
#include "Log.h"


namespace
{
    constexpr std::string ConfigFileName()
    {
        return std::string(APPLICATION_SHORT_NAME) + ".conf";
    }

    constexpr std::string AppConfigFileName()
    {
        return std::string(APPLICATION_SHORT_NAME) + ".app.conf";
    }
}

std::string UserConfigPath(const std::string& userConfigDir)
{
    return userConfigDir + "/" + ConfigFileName();
}

std::optional<std::string> AppConfigPath()
{
    const std::deque<std::string> configDirs = ::ConfigDirs();
    if(!configDirs.empty())
        return *configDirs.rbegin() + "/" + AppConfigFileName();

    return {};
}

void SaveAppConfig(const Config& appConfig)
{
    const std::optional<std::string>& targetPath = AppConfigPath();
    if(!targetPath) return;

    Log()->info("Writing config to \"{}\"", *targetPath);

    config_t config;
    config_init(&config);
    ConfigDestroy autoConfigDestroy(&config);

    config_setting_t* root = config_root_setting(&config);

    if(!config_write_file(&config, targetPath->c_str())) {
        Log()->error("Failed to save config. {}. {}:{}",
            config_error_text(&config),
            *targetPath,
            config_error_line(&config));
    };
}
