#pragma once

#include <glib.h>

#include "Config.h"
#include "Notification.h"

// should be thread safe
typedef std::function<void (const std::string& streamerId, NotificationType)> NotificationCallback;

int StreamerMain(
    const Config&,
    const NotificationCallback& = NotificationCallback(),
    GMainContext* = nullptr);

void StartStreamerThread(
    const Config&,
    const NotificationCallback&);
void StopStreamerThread();

//void PostConfigChanges(std::unique_ptr<ConfigChanges>&&);
