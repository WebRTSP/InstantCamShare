#include "SvgWidget.h"

#include <QPainter>


SvgWidget::SvgWidget(QWidget* parent) noexcept :
    QWidget(parent)
{
}

void SvgWidget::loadSvg(const QString& svgPath) noexcept
{
    _svgRenderer.load(svgPath);
    _svgRenderer.setAspectRatioMode(Qt::KeepAspectRatio);
}

void SvgWidget::paintEvent(QPaintEvent* /*event*/)
{
    if(!_svgRenderer.isValid())
        return;

    QPainter painter(this);
    _svgRenderer.render(&painter);
}
