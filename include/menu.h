#ifndef MENU_H
#define MENU_H
// ============================================================
//  menu.h  —— 菜单抽象基类（体现"继承 + 多态"的课程考点）
//
//  约定：
//  - 业务层不得直接使用 Menu 指针做 if/else 分发；分发只发生在 main.cpp。
//  - 派生类（StudentMenu / TeacherMenu）声明在各自 .cpp 内部即可，
//    对外只暴露 menus.h 里的三个函数。
// ============================================================

#include <iostream>
#include <string>

class Menu {
public:
    virtual ~Menu() = default;

    // 进入菜单主循环；用户选择"退出登录"时返回。
    virtual void show() = 0;

    // 菜单标题，供统一打印（可选重写）
    virtual std::string title() const = 0;

protected:
    // 统一的分隔线，派生类直接用
    static void hr() { std::cout << std::string(48, '-') << '\n'; }
};

#endif // MENU_H
