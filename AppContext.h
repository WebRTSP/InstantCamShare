#pragma once

#include <QPointer>

#include "Helpers/Actor.h"

#include "NotificationProxy.h"
#include "MainDialog.h"


struct AppContext
{
    NotificationProxy notificationProxy;
    Actor gstreamerActor;
    QPointer<MainDialog> mainDialog;
};
