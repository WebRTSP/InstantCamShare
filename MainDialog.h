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
    explicit MainDialog(AppContext*, QWidget* parent = nullptr) noexcept;

public:
    static void Show(AppContext* appContext) noexcept;

    ~MainDialog() noexcept;

private:
    Ui::MainDialog *const _ui;
    AppContext *const _appContext;
};
