#pragma once

#include <string_view>
#include <optional>

#include <spdlog/common.h>


struct Config
{
    struct ReStreamer;

    spdlog::level::level_enum logLevel = spdlog::level::info;
};

std::string UserConfigPath(const std::string& userConfigDir);

std::optional<std::string> AppConfigPath();
void SaveAppConfig(const Config& appConfig);
