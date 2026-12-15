#ifndef MAIN_WINDOW_H
#define MAIN_WINDOW_H

#include <QDialog>

#include "GradeSystem.h"

// 登录后的主窗口（当前是占位版）：显示当前用户，之后在这里接入三端具体页面。
class MainWindow : public QDialog {
public:
    MainWindow(GradeSystem& sys, User& user, QWidget* parent = nullptr);

private:
    GradeSystem& sys_;
    User& user_;
};

#endif // MAIN_WINDOW_H
