#pragma once

#include <optional>

#include <spdlog/common.h>

#include "Streamer.h"


struct Config
{
    std::string clientId;
    std::optional<Streamer::AgentCredentials> credentials;

    spdlog::level::level_enum logLevel = spdlog::level::info;
};

bool LoadAppConfig(Config* appConfig) noexcept;
bool SaveAppConfig(const Config& appConfig) noexcept;
