#pragma once

#include <QDialog>


namespace Ui
{
    class MainDialog;
}

struct AppContext;

class MainDialog final : public QDialog
{
    Q_OBJECT

private:
    explicit MainDialog(
        AppContext*,
        QWidget* parent = nullptr) noexcept;

public:
    static void Show(AppContext*) noexcept;

    ~MainDialog() noexcept;

private:
    void timerEvent(QTimerEvent*) override;

private slots:
    void startPreview();
    void toggleShare();

    void updateUi();

    void onStreamerActivated();
    void onStreamerDeactivated();

private:
    Ui::MainDialog *const _ui;
    AppContext *const _appContext;
    bool _streamerIsActive = false;
    int _updateTimer = 0;
};
