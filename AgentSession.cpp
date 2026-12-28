#include "AgentSession.h"

#include <CxxPtr/CPtr.h>

#include "RtspParser/RtspParser.h"


enum {
    MAX_MEDIA_SESSION_COUNT = 5,
    MIN_ICE_SERVERS_REFRESH_INTERVAL = 60, // seconds
};

AgentSession::AgentSession(
    const Config* config,
    const CreatePeer& createPeer,
    const SendRequest& sendRequest,
    const SendResponse& sendResponse) noexcept :
    StreamSession({}, createPeer, {}, sendRequest, sendResponse),
    _config(config)
{
}

bool AgentSession::authorize(
    const std::unique_ptr<rtsp::Request>& requestPtr) noexcept
{
    if(requestPtr->uri != rtsp::WildcardUri)
        return false;

    // empty access token not allowed by security reasons
    if(_config->accessToken.empty())
        return false;

    // TEARDOWN can be sent by signaling server itself and without auth token
    if(requestPtr->method == rtsp::Method::TEARDOWN)
        return true;

    const auto& [authType, credentials] = rtsp::ParseAuthentication(*requestPtr);

    if(authType != rtsp::Authentication::Bearer) // FIXME?
        return false;

    if(credentials.accessToken == _config->accessToken)
        return true;

    return false;
}

bool AgentSession::onDescribeRequest(
    std::unique_ptr<rtsp::Request>&& requestPtr) noexcept
{
    if(mediaSessionCount() + _pendingRequests.size() >= MAX_MEDIA_SESSION_COUNT) {
        sendNotEnoughBandwidth(requestPtr->cseq);
        return true;
    }

    if(_iceServersRequest) {
        _pendingRequests.emplace_back(std::move(requestPtr));
        return true;
    }

    const auto now = std::chrono::steady_clock::now();
    const bool iceServersOutdated =
        iceServersTime + std::chrono::seconds(MIN_ICE_SERVERS_REFRESH_INTERVAL) < now;
    if(iceServersOutdated) {
        _pendingRequests.emplace_back(std::move(requestPtr));

        _iceServersRequest = requestGetParameter(
            rtsp::WildcardUri,
            rtsp::TextParametersContentType,
            "ice-servers\r\n");

        return true;
    }

    assert(_pendingRequests.empty());

    StreamSession::onDescribeRequest(std::move(requestPtr));

    return true;
}

bool AgentSession::onGetParameterResponse(
    const rtsp::Request& request,
    const rtsp::Response& response) noexcept
{
    if(!_iceServersRequest || *_iceServersRequest != response.cseq)
        return false;

    _iceServersRequest.reset();

    if(!StreamSession::onGetParameterResponse(request, response))
        return false;

    rtsp::Parameters parameters;
    if(!rtsp::ParseParameters(response.body, &parameters))
        return false;

    WebRTCConfig::IceServers iceServers;

    auto stunServerIt = parameters.find("stun-server");
    if(parameters.end() != stunServerIt && !stunServerIt->second.empty())
        iceServers.push_back(stunServerIt->second);

    auto turnServerIt = parameters.find("turn-server");
    if(parameters.end() != turnServerIt && !turnServerIt->second.empty())
        iceServers.push_back(turnServerIt->second);

    auto turnsServerIt = parameters.find("turns-server");
    if(parameters.end() != turnsServerIt && !turnsServerIt->second.empty())
        iceServers.push_back(turnsServerIt->second);

    if(!iceServers.empty()) {
        std::shared_ptr<WebRTCConfig> webRTCConfig = std::make_shared<WebRTCConfig>(*this->webRTCConfig());
        if(!iceServers.empty())
            webRTCConfig->iceServers.swap(iceServers);
        setWebRTCConfig(std::move(webRTCConfig));
    }
    iceServersTime = std::chrono::steady_clock::now();

    auto pendingRequests = std::move(_pendingRequests);
    for(auto& request: pendingRequests) {
        StreamSession::onDescribeRequest(std::move(request));
    }

    return true;
}
