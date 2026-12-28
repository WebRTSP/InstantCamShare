#include "GstVideoBuffer.h"


namespace
{
    enum
    {
        MAX_PLANE_COUNT = 4,
    };
}

std::optional<QVideoFrameFormat>
GstVideoBuffer::GstVideoInfo2QVideoFrameFormat(const GstVideoInfo& videoInfo) noexcept
{
    QVideoFrameFormat::PixelFormat pixelFormat;
    switch(GST_VIDEO_INFO_FORMAT(&videoInfo)) {
    case GST_VIDEO_FORMAT_I420:
        pixelFormat = QVideoFrameFormat::Format_YUV420P;
        break;
    default:
        assert(false);
        return std::nullopt;
    }

    return QVideoFrameFormat(
        QSize(
            GST_VIDEO_INFO_WIDTH(&videoInfo),
            GST_VIDEO_INFO_HEIGHT(&videoInfo)),
        pixelFormat);
}

GstVideoBuffer::GstVideoBuffer(
    const QVideoFrameFormat& format,
    GstBuffer* gstBuffer,
    const GstVideoInfo& videoInfo) :
    _format(format),
    _bufferPtr(gst_buffer_ref(gstBuffer)),
    _videoInfo(videoInfo)
{
    assert(gstBuffer);
}

GstVideoBuffer::~GstVideoBuffer()
{
    unmap();
}

QAbstractVideoBuffer::MapData
GstVideoBuffer::map(QVideoFrame::MapMode mode)
{
    if(mode != QVideoFrame::MapMode::ReadOnly)
        return {};

    if(!_bufferPtr)
        return {};

    if(!_videoFrame.has_value()) {
        GstVideoFrame videoFrame;
        if(!gst_video_frame_map(
            &videoFrame,
            &_videoInfo,
            _bufferPtr.get(),
            GST_MAP_READ))
        {
            return {};
        }
        _videoFrame = videoFrame;
    }

    GstVideoFrame& videoFrame = _videoFrame.value();

    const unsigned planeCount = GST_VIDEO_FRAME_N_PLANES(&videoFrame);
    assert(planeCount <= MAX_PLANE_COUNT);
    if(planeCount > MAX_PLANE_COUNT)
        return {};

    QAbstractVideoBuffer::MapData mapData {
        .planeCount = static_cast<int>(planeCount)
    };

    for(unsigned plane = 0; plane < planeCount; ++plane) {
        mapData.data[plane] =
            static_cast<uchar*>(GST_VIDEO_FRAME_PLANE_DATA(&videoFrame, plane));
        mapData.bytesPerLine[plane] =
            GST_VIDEO_FRAME_PLANE_STRIDE(&videoFrame, plane);

        gint components[GST_VIDEO_MAX_COMPONENTS];
        gst_video_format_info_component(_videoInfo.finfo, plane, components);
        assert(components[0] >= 0);
        mapData.dataSize[plane] =
            GST_VIDEO_FRAME_PLANE_STRIDE(&videoFrame, plane) *
            GST_VIDEO_INFO_COMP_HEIGHT(&_videoInfo, components[0]);
    }

    return mapData;
}

void GstVideoBuffer::GstVideoBuffer::unmap()
{
    if(_videoFrame.has_value()) {
        gst_video_frame_unmap(&_videoFrame.value());
        _videoFrame.reset();
    }
}

