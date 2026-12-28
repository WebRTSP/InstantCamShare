#include "Streamer.h"

#include <memory>
#include <chrono>

#include <QStringView>
#include <QAbstractVideoBuffer>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QJsonObject>
#include <QRandomGenerator>

#include <gst/video/video.h>

#include "Helpers/Actor.h"
#include "WebRTSP/RtStreaming/GstRtStreaming/GstCameraStreamer.h"
#include "WebRTSP/Signalling/WsClient.h"

#include "AgentSession.h"
#include "GstVideoBuffer.h"


namespace
{
    inline constexpr const char* CredentialsEndpoint = "https://signaling.webrtsp.org:5443/api/credentials";
    inline constexpr const char* SignalingServer = "webrtsps://signaling.webrtsp.org";

    inline constexpr QLatin1StringView ViewUrlTemplate("https://signaling.webrtsp.org/view#%1@%2");

    inline constexpr QLatin1StringView ApplicationJson("application/json");

    enum
    {
        RETRY_DELAY_MIN = 3,
        RETRY_DELAY_MAX = 5,
        ACCESS_TOKEN_RAW_SIZE = 8,
    };

    using namespace std::chrono_literals;
    inline constexpr std::chrono::seconds SharingDuration = 15s;

    std::string GenerateToken()
    {
        QByteArray rawToken(ACCESS_TOKEN_RAW_SIZE, Qt::Uninitialized);

        assert(ACCESS_TOKEN_RAW_SIZE % sizeof(unsigned) == 0);

        QRandomGenerator::system()->fillRange(
            reinterpret_cast<unsigned*>(rawToken.data()),
            rawToken.size() / sizeof(unsigned));

        return rawToken.toBase64(
            QByteArray::Base64UrlEncoding |
            QByteArray::OmitTrailingEquals).toStdString();
    }

    std::optional<WsClient::AgentCredentials>
    ParseCredentialsReply(const QByteArray& reply) noexcept
    {
        QJsonParseError parseError {};
        const QJsonDocument replyDocument = QJsonDocument::fromJson(
            reply,
            &parseError);

        if(parseError.error != QJsonParseError::NoError)
            return std::nullopt;

        if(!replyDocument.isObject())
            return std::nullopt;

        const QString agentIdName = QStringLiteral("agent_id");
        const QString accessTokenName = QStringLiteral("access_token");

        const QJsonObject replyObject = replyDocument.object();
        if(!replyObject.contains(agentIdName) || !replyObject.contains(accessTokenName))
            return std::nullopt;

        auto agentIdIt = replyObject.find(agentIdName);
        auto accessTokenIt = replyObject.find(accessTokenName);
        if(agentIdIt == replyObject.end() || accessTokenIt == replyObject.end())
            return std::nullopt;

        if(!agentIdIt->isString() || !accessTokenIt->isString())
            return std::nullopt;

        return WsClient::AgentCredentials {
            .agentId = agentIdIt->toString().toStdString(),
            .accessToken = accessTokenIt->toString().toStdString()
        };
    }
}

// should be accessed only from Actor actions
struct Streamer::ActorContext :
    public Actor::Context,
    public WsClient::Callbacks,
    public WsClient::SessionFactory,
    public GstCameraStreamer::Callbacks
{
    ActorContext(
        Streamer* owner,
        const std::string& clientId,
        const std::optional<AgentCredentials>& agentCredentials) :
        owner(owner),
        clientId(clientId),
        agentCredentials(agentCredentials) {}

    void activate(Actor*, GMainContext* mainContext, GMainLoop* mainLoop) noexcept override
    {
        this->mainContext = mainContext;
        this->mainLoop = mainLoop;
    }

    void deactivate() noexcept override
    {
        this->mainContext = nullptr;
        this->mainLoop = nullptr;
    }

    void onConnected() noexcept override
    {
        QMetaObject::invokeMethod(
            owner,
            &Streamer::onWsClientConnected,
            Qt::QueuedConnection);
    }

    void onDisconnected(unsigned statusCode) noexcept override
    {
        QMetaObject::invokeMethod(
            owner,
            &Streamer::onWsClientDisconnected,
            Qt::QueuedConnection,
            statusCode);
    }

    void onPeerAttached(
        GstStreamingSource*,
        const std::string& /*id*/,
        unsigned peerCount) noexcept override
    {
        emit owner->activeViewersCountChanged(peerCount);
    }

    void onPeerDetached(
        GstStreamingSource*,
        const std::string& /*id*/,
        unsigned peerCount) noexcept override
    {
        emit owner->activeViewersCountChanged(peerCount);
    }

    void updateAuth(
        Streamer* streamer,
        std::optional<WsClient::AgentCredentials>&& newAgentCredentials,
        bool forceRegenerateAccessToken) noexcept;

    virtual std::unique_ptr<rtsp::Session>
    createAgentSession(
        const std::string& clientId,
        const std::string& agentId,
        const std::string& accessToken,
        const rtsp::Session::SendRequest&,
        const rtsp::Session::SendResponse&) noexcept override;

    const std::string clientId;
    Streamer *const owner;
    std::optional<WsClient::AgentCredentials> agentCredentials;

    GMainContext* mainContext = nullptr;
    GMainLoop* mainLoop = nullptr;

    std::unique_ptr<GstCameraStreamer> cameraStreamer;
    std::unique_ptr<WsClient> wsClient;

    AgentSession::Config agentSessionConfig;
};

void Streamer::ActorContext::updateAuth(
    Streamer* streamer,
    std::optional<WsClient::AgentCredentials>&& newAgentCredentials,
    bool forceRegenerateAccessToken) noexcept
{
    bool urlUpdated = false;
    if(newAgentCredentials.has_value()) {
        urlUpdated = !agentCredentials.has_value() ||
            agentCredentials->agentId != newAgentCredentials->agentId;
        agentCredentials = std::move(newAgentCredentials);
    }

    if(forceRegenerateAccessToken || agentSessionConfig.accessToken.empty()) {
        agentSessionConfig.accessToken = GenerateToken();
        urlUpdated = true;
    }

    if(urlUpdated) {
        emit streamer->viewUrlUpdated(
            QString(ViewUrlTemplate)
                .arg(agentSessionConfig.accessToken)
                .arg(agentCredentials->agentId));
    }
}

std::unique_ptr<rtsp::Session> Streamer::ActorContext::createAgentSession(
    const std::string& clientId,
    const std::string& agentId,
    const std::string& accessToken,
    const rtsp::Session::SendRequest& sendRequest,
    const rtsp::Session::SendResponse& sendResponse) noexcept
{
    return std::make_unique<AgentSession>(
        &agentSessionConfig,
        [this] (const std::string& uri) -> std::unique_ptr<WebRTCPeer> {
            if(uri != rtsp::WildcardUri)
                return nullptr;

            return cameraStreamer->createPeer();
        },
        sendRequest,
        sendResponse);
};

struct Streamer::RenderDelegate : public GstCameraStreamer::RenderDelegate
{
    RenderDelegate(
        Streamer* owner,
        QVideoSink* videoSink) :
        owner(owner),
        videoSink(videoSink) {}

    void render(GstCaps*, GstBuffer*) noexcept override;

    Streamer *const owner;
    QVideoSink* videoSink;
};

void Streamer::RenderDelegate::render(GstCaps* caps, GstBuffer* buffer) noexcept
{
    if(!caps || !buffer)
        return;

    GstVideoInfo videoInfo;
    if(!gst_video_info_from_caps(&videoInfo, caps))
        return;

    std::optional<QVideoFrameFormat> frameFormat =
        GstVideoBuffer::GstVideoInfo2QVideoFrameFormat(videoInfo);
    if(!frameFormat.has_value())
        return;

    std::unique_ptr<GstVideoBuffer> gstVideoBuffer =
        std::make_unique<GstVideoBuffer>(frameFormat.value(), buffer, videoInfo);
    videoSink->setVideoFrame(QVideoFrame(std::move(gstVideoBuffer)));
}

struct Streamer::Private
{
    Private(
        Streamer* owner,
        const std::string& clientId,
        const std::optional<AgentCredentials>& agentCredentials) noexcept :
        clientId(clientId),
        credentialsState(agentCredentials.has_value() ?
            CredentialsState::Available:
            CredentialsState::Missing),
        actorContext(std::make_shared<ActorContext>(
            owner,
            clientId,
            agentCredentials)),
        actor(actorContext) {}

    const std::string clientId;

    enum class CredentialsState
    {
        Missing,
        Fetching,
        Available
    } credentialsState;
    std::optional<WsClient::AgentCredentials> agentCredentials; // temporary storage

    std::shared_ptr<ActorContext> actorContext;
    Actor actor;

    std::shared_ptr<RenderDelegate> renderDelegate;

    bool streamerActivated = false;

    QNetworkAccessManager networkAccessManager;
    QTimer retryTimer;

    QTimer streamingTimer;

    QString viewUrl;
    unsigned activeViewersCount = 0;
};

Streamer::Streamer(
    const std::string& clientId,
    const std::optional<AgentCredentials>& agentCredentials) noexcept :
    _p(std::make_unique<Private>(this, clientId, agentCredentials))
{
    _p->retryTimer.setSingleShot(true);
    connect(&_p->retryTimer, &QTimer::timeout, this, &Streamer::retry);
    connect(this, &Streamer::viewUrlUpdated,
        this, [this] (const QString& viewUrl) {
            _p->viewUrl = viewUrl;
        });
    connect(this, &Streamer::activeViewersCountChanged,
        this, [this] (unsigned count) {
            _p->activeViewersCount = count;
        });

    _p->streamingTimer.setSingleShot(true);
    _p->streamingTimer.setInterval(SharingDuration);
    connect(&_p->streamingTimer, &QTimer::timeout, this, &Streamer::deactivateStreamer);

    _p->actor.postAction([
        context = _p->actorContext.get()
    ] () {
        if(!context->cameraStreamer) {
            context->cameraStreamer = std::make_unique<GstCameraStreamer>();
            context->cameraStreamer->setCallbacks(context);
        }
    });
}

Streamer::~Streamer() noexcept
{
}

QString Streamer::viewUrl() const noexcept
{
    return _p->viewUrl;
}

unsigned Streamer::activeViewersCount() const noexcept
{
    return _p->activeViewersCount;
}

std::chrono::milliseconds Streamer::remainingStreamingTime() const noexcept
{
    return _p->streamingTimer.remainingTimeAsDuration();
}

void Streamer::activatePreview(QVideoSink* videoSink) noexcept
{
    assert(!_p->renderDelegate);
    if(_p->renderDelegate)
        return;

    _p->renderDelegate = std::make_shared<RenderDelegate>(this, videoSink);

    _p->actor.postAction([
        renderDelegate = _p->renderDelegate,
        context = _p->actorContext.get()
    ] () {
        if(!context->cameraStreamer->activatePreview(std::move(renderDelegate))) {
            emit context->owner->internalError();
            return;
        }
    });
}

void Streamer::deactivatePreview() noexcept
{
    if(!_p->renderDelegate)
        return;

    // FIXME? is there any way to prevent use sendAction?
    _p->actor.sendAction([context = _p->actorContext.get()] () {
        if(!context->cameraStreamer)
            return;

        context->cameraStreamer->deactivatePreview();
    });

    _p->renderDelegate.reset();
}

void Streamer::fetchCredentials() noexcept
{
    typedef Private::CredentialsState CredentialsState;

    assert(_p->credentialsState == CredentialsState::Missing);
    if(_p->credentialsState != CredentialsState::Missing)
        return;

    _p->credentialsState = CredentialsState::Fetching;

    QNetworkRequest request(QUrl{CredentialsEndpoint});
    request.setHeader(QNetworkRequest::ContentTypeHeader, ApplicationJson.toString());

    QByteArray jsonData = QJsonDocument(
        QJsonObject {
            { QStringLiteral("client_id"), QString::fromStdString(_p->clientId) }
        }).toJson(QJsonDocument::Compact);

    QNetworkReply* reply = _p->networkAccessManager.post(request, jsonData);
    connect(reply, &QNetworkReply::finished,
        this, &Streamer::fetchCredentialsFinished);
}

void Streamer::startRetryTimer() noexcept
{
    _p->retryTimer.start(
        QRandomGenerator::global()->bounded(
            RETRY_DELAY_MIN * 1000,
            RETRY_DELAY_MAX * 1000));
}

void Streamer::fetchCredentialsFinished()
{
    typedef Private::CredentialsState CredentialsState;

    QNetworkReply* reply = qobject_cast<QNetworkReply*>(sender());
    if(!reply)
        return;

    reply->deleteLater();

    const QString contentType =
        reply->header(QNetworkRequest::ContentTypeHeader).toString();

    if(reply->error() == QNetworkReply::NoError &&
        QString::compare(ApplicationJson, contentType, Qt::CaseInsensitive) == 0)
    {
        std::optional<WsClient::AgentCredentials> agentCredentials =
            ParseCredentialsReply(reply->readAll());
        if(agentCredentials.has_value()) {
            _p->credentialsState = CredentialsState::Available;
            _p->agentCredentials = std::move(agentCredentials);

            emit agentCredentialsUpdated(_p->agentCredentials.value());

            if(_p->streamerActivated)
                activateStreamer();

            return;
        }
    }

    if(_p->streamerActivated)
        startRetryTimer();
}

void Streamer::retry()
{
    if(_p->streamerActivated)
        activateStreamer();
}

void Streamer::onWsClientConnected()
{
    emit onStreamerActivated();
    _p->streamingTimer.start();
}

void Streamer::onWsClientDisconnected(unsigned statusCode)
{
    typedef Private::CredentialsState CredentialsState;

    if(statusCode == rtsp::StatusCode::UNAUTHORIZED)
        _p->credentialsState = CredentialsState::Missing;

    if(_p->streamerActivated)
        startRetryTimer();
    else {
        _p->activeViewersCount = 0;
        emit onStreamerDeactivated();
    }
}

void Streamer::regenerateAccessToken() noexcept
{
    _p->actor.postAction([
        this,
        agentCredentials = std::move(_p->agentCredentials),
        context = _p->actorContext.get()
    ] () mutable {
        context->updateAuth(this, std::move(agentCredentials), true);
    });
}

bool Streamer::streamerActivated() const noexcept
{
    return _p->streamerActivated;
}

void Streamer::activateStreamer() noexcept
{
    typedef Private::CredentialsState CredentialsState;

    if(_p->streamerActivated)
        return;

    _p->streamerActivated = true;

    switch(_p->credentialsState) {
    case CredentialsState::Missing:
        fetchCredentials();
        return;
    case CredentialsState::Fetching:
        assert(false); // FIXME?
        return;
    case CredentialsState::Available:
        break;
    }

    _p->actor.postAction([
        agentCredentials = std::move(_p->agentCredentials),
        context = _p->actorContext.get()
    ] () mutable {
        context->updateAuth(context->owner, std::move(agentCredentials), false);

        if(!context->wsClient) {
            if(!context->agentCredentials.has_value()) {
                assert(false);
                return;
            }

            WsClientConfig clientConfig;
            if(!WebRTSPUrlParse(SignalingServer, &clientConfig)) {
                emit context->owner->internalError();
                return;
            }

            std::unique_ptr<WsClient> wsClient = std::make_unique<WsClient>(
                clientConfig,
                context,
                context);

            if(!wsClient->init(context->mainLoop)) {
                assert(false), context->agentCredentials;
                return;
            }

            context->wsClient = std::move(wsClient);

            context->wsClient->connectAsAgent(
                context->clientId,
                context->agentCredentials);
        } else {
            WsClient& wsClient = *context->wsClient;

            switch(wsClient.state()) {
            case WsClient::State::Disconnected:
                wsClient.connectAsAgent(
                    context->clientId,
                    context->agentCredentials);
                break;
            case WsClient::State::Connecting:
            case WsClient::State::Connected:
                if(context->clientId != wsClient.clientId() ||
                   (context->agentCredentials.has_value() &&
                    context->agentCredentials != wsClient.agentCredentials()))
                {
                    wsClient.disconnect();
                }
                break;
            case WsClient::State::Disconnecting:
                break;
            }
        }
    });
}

void Streamer::deactivateStreamer() noexcept
{
    if(!_p->streamerActivated)
        return;

    _p->streamerActivated = false;
    _p->retryTimer.stop();
    _p->streamingTimer.stop();

    _p->actor.postAction([
        context = _p->actorContext.get()
    ] () {
        assert(context->wsClient);
        if(!context->wsClient)
            return;

        switch(context->wsClient->state()) {
            case WsClient::State::Disconnected:
                break;
            case WsClient::State::Connecting:
            case WsClient::State::Connected:
                context->wsClient->disconnect();
                break;
            case WsClient::State::Disconnecting:
                break;
        }
    });
}

void Streamer::toggleStreamer() noexcept
{
    if(_p->streamerActivated)
        deactivateStreamer();
    else
        activateStreamer();
}
