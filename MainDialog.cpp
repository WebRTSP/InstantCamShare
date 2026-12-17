#include "MainDialog.h"
#include "ui_MainDialog.h"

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

MainDialog::MainDialog(AppContext* appContext, QWidget* parent) noexcept :
    QDialog(parent),
    _ui(new Ui::MainDialog),
    _appContext(appContext)
{
    _ui->setupUi(this);
    setWindowTitle(APPLICATION_SHORT_NAME);

    connect(_ui->hideButton, &QPushButton::pressed, this, &QDialog::accept);

    setAttribute(Qt::WA_DeleteOnClose);

    Q_ASSERT(!_appContext->mainDialog);
    _appContext->mainDialog = this;
}

MainDialog::~MainDialog() noexcept
{
    delete _ui;
}
