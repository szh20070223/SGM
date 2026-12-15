#include "main_window.h"

#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

MainWindow::MainWindow(GradeSystem& sys, User& user, QWidget* parent)
    : QDialog(parent), sys_(sys), user_(user) {
    setWindowTitle(QStringLiteral("学生成绩管理系统"));
    resize(720, 460);

    auto* title = new QLabel(
        QStringLiteral("欢迎，%1（%2）")
            .arg(QString::fromStdString(user_.acc.name))
            .arg(QString::fromStdString(user_.role_name())),
        this);
    title->setStyleSheet(QStringLiteral("font-size: 16px; font-weight: bold;"));

    auto* hint = new QLabel(
        QStringLiteral("数据目录：%1\n\n"
                       "这里是界面占位页：后续把学生 / 教师 / 管理员三个角色页接进来。")
            .arg(QString::fromStdString(sys_.data_dir())),
        this);
    hint->setWordWrap(true);

    auto* logout = new QPushButton(QStringLiteral("退出登录"), this);
    connect(logout, &QPushButton::clicked, this, &QDialog::accept);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(title);
    layout->addWidget(hint);
    layout->addStretch();
    layout->addWidget(logout, 0, Qt::AlignRight);
}
