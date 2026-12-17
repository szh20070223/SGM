#include "login_dialog.h"

#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

LoginDialog::LoginDialog(GradeSystem& sys, QWidget* parent)
    : QDialog(parent), sys_(sys) {
    setWindowTitle(QStringLiteral("学生成绩管理系统 · 登录"));
    setMinimumWidth(360);

    role_ = new QComboBox(this);
    role_->addItem(QStringLiteral("学生"), static_cast<int>(Role::Student));
    role_->addItem(QStringLiteral("教师"), static_cast<int>(Role::Teacher));
    role_->addItem(QStringLiteral("管理员"), static_cast<int>(Role::Admin));

    id_ = new QLineEdit(this);
    pwd_ = new QLineEdit(this);
    pwd_->setEchoMode(QLineEdit::Password);

    message_ = new QLabel(this);
    message_->setStyleSheet(QStringLiteral("color: #c0392b;"));

    auto* form = new QFormLayout;
    form->addRow(QStringLiteral("角色"), role_);
    form->addRow(QStringLiteral("账号"), id_);
    form->addRow(QStringLiteral("密码"), pwd_);

    auto* login = new QPushButton(QStringLiteral("登录"), this);
    login->setDefault(true);
    auto* quit = new QPushButton(QStringLiteral("退出"), this);

    auto* buttons = new QHBoxLayout;
    buttons->addStretch();
    buttons->addWidget(login);
    buttons->addWidget(quit);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(message_);
    layout->addLayout(buttons);

    connect(login, &QPushButton::clicked, this, [this] { try_login(); });
    connect(pwd_, &QLineEdit::returnPressed, this, [this] { try_login(); });
    connect(quit, &QPushButton::clicked, this, &QDialog::reject);
}

void LoginDialog::try_login() {
    const Role role = static_cast<Role>(role_->currentData().toInt());
    const std::string id = id_->text().trimmed().toStdString();
    const std::string pwd = pwd_->text().toStdString();

    User* u = sys_.login(role, id, pwd);
    if (u == nullptr) {
        if (sys_.is_locked(role, id)) {
            message_->setText(QStringLiteral("登录失败：账号已被锁定（连续密码错误），请联系管理员解锁。"));
        } else if (sys_.failed_login_attempts(role, id) > 0) {
            message_->setText(QStringLiteral("登录失败：账号或密码错误（已连续失败 %1 次，上限 %2 次；"
                                             "仅学生账号会锁定）。")
                                  .arg(sys_.failed_login_attempts(role, id))
                                  .arg(GradeSystem::max_login_attempts()));
        } else {
            message_->setText(QStringLiteral("登录失败：账号或密码错误，或账号已被禁用。"));
        }
        return;
    }
    user_ = u;
    accept();
}
