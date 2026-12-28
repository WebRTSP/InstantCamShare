#pragma once

#include <QWidget>
#include <QSvgRenderer>


class SvgWidget : public QWidget
{
    Q_OBJECT

public:
    SvgWidget(QWidget* parent = nullptr) noexcept;

    void loadSvg(const QString& svgPath) noexcept;

protected:
    void paintEvent(QPaintEvent*) override;

private:
    QSvgRenderer _svgRenderer;
};
