#include "MainDialog.h"
#include "ui_MainDialog.h"

#include <QGuiApplication>
#include <QClipboard>

#include "Constants.h"
#include "AppContext.h"


void MainDialog::Show(AppContext* appContext) noexcept
{
    if(appContext->mainDialog) {
        appContext->mainDialog->activateWindow();
    } else {
        appContext->mainDialog = new MainDialog(appContext);
        appContext->mainDialog->show();
    }
}

MainDialog::MainDialog(
    AppContext* appContext,
    QWidget* parent) noexcept :
    QDialog(parent),
    _ui(new Ui::MainDialog),
    _appContext(appContext)
{
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle(APPLICATION_SHORT_NAME);

    _ui->setupUi(this);
    _ui->svgWidget->loadSvg(QStringLiteral(":/icons/camera-video-dark.svg"));
    _ui->cameraStackedWidget->setCurrentWidget(_ui->splashPage);

    connect(_ui->toggleShareButton, &QPushButton::pressed, this, &MainDialog::toggleShare);
    connect(_ui->hideButton, &QPushButton::pressed, this, &QDialog::accept);
    connect(_ui->copyButton, &QPushButton::pressed,
        this, [this] () {
            QGuiApplication::clipboard()->setText(_ui->previewUrl->text());
        });
    connect(_ui->cameraPage->videoSink(), &QVideoSink::videoFrameChanged,
        this, [this] () {
            _ui->cameraStackedWidget->setCurrentWidget(_ui->cameraPage);
            disconnect(_ui->cameraPage->videoSink(), &QVideoSink::videoFrameChanged,
                this, nullptr);
            updateUi();
        });

    connect(&_appContext->streamer, &Streamer::viewUrlUpdated, this, &MainDialog::updateUi);
    connect(&_appContext->streamer, &Streamer::activeViewersCountChanged,
        this, [this] () {
            _ui->activeViewers->setText(
                QString::number(_appContext->streamer.activeViewersCount()));
        });

    connect(&_appContext->streamer, &Streamer::onStreamerActivated,
        this, &MainDialog::onStreamerActivated);
    connect(&_appContext->streamer, &Streamer::onStreamerDeactivated,
        this, &MainDialog::onStreamerDeactivated);

    Q_ASSERT(!_appContext->mainDialog);
    _appContext->mainDialog = this;

    updateUi();

    startPreview();

    if(_appContext->streamer.streamerActivated())
        _updateTimer = startTimer(std::chrono::milliseconds(200));
}

MainDialog::~MainDialog() noexcept
{
    _appContext->streamer.deactivatePreview();

    delete _ui;
}

void MainDialog::updateUi()
{
    if(_appContext->streamer.streamerActivated()) {
        _ui->toggleShareButton->setText(tr("Stop sharing"));
    } else {
        _ui->toggleShareButton->setText(tr("Start sharing"));
        _ui->previewUrl->clear();
        _ui->timeLeft->clear();
        _ui->activeViewers->clear();
        _ui->infoWidget->hide();
    }

    if(_streamerIsActive) {
        _ui->previewUrl->setText(_appContext->streamer.viewUrl());
        _ui->previewUrl->home(false);
        _ui->activeViewers->setText(
            QString::number(_appContext->streamer.activeViewersCount()));
        _ui->activeViewers->home(false);
        _ui->infoWidget->show();
    }

    const bool cameraActive =
        _ui->cameraStackedWidget->currentWidget() == _ui->cameraPage;
    const bool hasPreviewUrl = !_ui->previewUrl->text().isEmpty();

    _ui->toggleShareButton->setEnabled(cameraActive || cameraActive);
    _ui->copyButton->setEnabled(cameraActive && hasPreviewUrl);
}

void MainDialog::startPreview()
{
    _appContext->streamer.activatePreview(_ui->cameraPage->videoSink());
}

void MainDialog::toggleShare()
{
    _appContext->streamer.toggleStreamer();

    updateUi();
}

void MainDialog::onStreamerActivated()
{
    if(_appContext->streamer.streamerActivated())
        _updateTimer = startTimer(std::chrono::milliseconds(200));

    _streamerIsActive = true;

    updateUi();
}

void MainDialog::onStreamerDeactivated()
{
    if(_updateTimer > 0) {
        killTimer(_updateTimer);
        _updateTimer = 0;
    }

    _streamerIsActive = false;

    updateUi();
}

void MainDialog::timerEvent(QTimerEvent*)
{
    _ui->timeLeft->setText(
        QTime::fromMSecsSinceStartOfDay(
            _appContext->streamer.remainingStreamingTime().count()
        ).toString("mm:ss"));
}
