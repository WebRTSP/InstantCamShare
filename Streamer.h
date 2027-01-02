#pragma once

#include <QObject>
#include <QVideoSink>
#include <QNetworkAccessManager>
#include <QTimer>

#include "WebRTSP/SoupWsClient/SoupWsClient.h"


class Streamer final : public QObject
{
    Q_OBJECT

    struct ActorContext;
    struct RenderDelegate;

public:
    typedef SoupWsClient::AgentCredentials AgentCredentials;

    Streamer(const Streamer&) = delete;
    Streamer(Streamer&&) = delete;
    Streamer& operator = (const Streamer&) = delete;
    Streamer& operator = (Streamer&&) = delete;

    Streamer(
        const std::string& clientId,
        const std::optional<AgentCredentials>& agentCredentials) noexcept;
    ~Streamer() noexcept;

    QString viewUrl() const noexcept;
    bool streamerActivated() const noexcept;
    unsigned activeViewersCount() const noexcept;
    std::chrono::milliseconds remainingStreamingTime() const noexcept;

public slots:
    void activatePreview(QVideoSink*) noexcept;
    void deactivatePreview() noexcept;

    // regenerates access token (and view URL as consequence) asynchronously
    void regenerateAccessToken() noexcept;

    void activateStreamer() noexcept;
    void deactivateStreamer() noexcept;
    void toggleStreamer() noexcept;

signals:
    void internalError();

    void agentCredentialsUpdated(const AgentCredentials&);
    void viewUrlUpdated(const QString&);

    void onStreamerActivated();
    void activeViewersCountChanged(unsigned);
    void onStreamerDeactivated();

private:
    void fetchCredentials() noexcept;
    void startRetryTimer() noexcept;

    void onWsClientConnected();
    void onWsClientDisconnected(unsigned statusCode);

private slots:
    void fetchCredentialsFinished();
    void retry();

private:
    struct Private;
    std::unique_ptr<Private> _p;
};
