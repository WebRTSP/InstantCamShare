#pragma once

#include <QPointer>

#include "MainDialog.h"
#include "Streamer.h"


struct AppContext
{
    bool terminating = false;
    Streamer streamer;
    QPointer<MainDialog> mainDialog;
};
