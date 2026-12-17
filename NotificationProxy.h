#pragma once

#include <QObject>

#include "Notification.h"


class NotificationProxy: public QObject
{
    Q_OBJECT

public:
    void postNotification(NotificationType type)
        { emit notification(type); }

signals:
    void notification(NotificationType);
};
