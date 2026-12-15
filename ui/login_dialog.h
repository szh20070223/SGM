#ifndef LOGIN_DIALOG_H
#define LOGIN_DIALOG_H

#include <QDialog>

#include "GradeSystem.h"

class QComboBox;
class QLabel;
class QLineEdit;

// 登录窗口：角色 + 账号 + 密码，成功后 user() 返回登录用户（生命周期归 GradeSystem）
class LoginDialog : public QDialog {
public:
    explicit LoginDialog(GradeSystem& sys, QWidget* parent = nullptr);

    User* user() const { return user_; }

private:
    void try_login();

    GradeSystem& sys_;
    User* user_ = nullptr;
    QComboBox* role_ = nullptr;
    QLineEdit* id_ = nullptr;
    QLineEdit* pwd_ = nullptr;
    QLabel* message_ = nullptr;
};

#endif // LOGIN_DIALOG_H
