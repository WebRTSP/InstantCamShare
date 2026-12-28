#include <QAbstractVideoBuffer>

#include <gst/gst.h>
#include <gst/video/video.h>
#include "CxxPtr/GstPtr.h"


class GstVideoBuffer final: public QAbstractVideoBuffer
{
public:
    static std::optional<QVideoFrameFormat>
    GstVideoInfo2QVideoFrameFormat(const GstVideoInfo& videoInfo) noexcept;

    GstVideoBuffer(
        const QVideoFrameFormat&,
        GstBuffer*,
        const GstVideoInfo&);
    ~GstVideoBuffer() override;

    MapData map(QVideoFrame::MapMode mode) override;
    void unmap() override;
    QVideoFrameFormat format() const override { return _format; }

private:
    const QVideoFrameFormat _format;
    GstBufferPtr _bufferPtr;
    const GstVideoInfo _videoInfo;

    std::optional<GstVideoFrame> _videoFrame;
};
