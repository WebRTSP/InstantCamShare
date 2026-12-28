#pragma once

#include "RtspSession/StreamSession.h"


class AgentSession : public rtsp::StreamSession
{
public:
    struct Config
    {
        std::string accessToken;
    };

    AgentSession(
        const Config*,
        const CreatePeer& createPeer,
        const SendRequest& sendRequest,
        const SendResponse& sendResponse) noexcept;

protected:
    bool authorize(const std::unique_ptr<rtsp::Request>&) noexcept override;

    bool onDescribeRequest(std::unique_ptr<rtsp::Request>&&) noexcept override;

    bool onGetParameterResponse(
        const rtsp::Request&,
        const rtsp::Response&) noexcept override;

private:
    const Config* _config;

    std::chrono::steady_clock::time_point iceServersTime;

    std::optional<rtsp::CSeq> _iceServersRequest;
    std::deque<std::unique_ptr<rtsp::Request>> _pendingRequests;
};
