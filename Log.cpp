#include "Log.h"

#include <spdlog/spdlog.h>
#include <spdlog/sinks/stdout_sinks.h>

#include "Constants.h"


const std::shared_ptr<spdlog::logger>& Log() noexcept
{
    static std::shared_ptr<spdlog::logger> Logger = [] () {
        std::shared_ptr<spdlog::logger> logger =
            spdlog::stdout_logger_st(APPLICATION_SHORT_NAME);
        return logger;
    } ();

    return Logger;
}
