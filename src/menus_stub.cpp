// ============================================================
//  menus_stub.cpp —— 尚未实现的菜单入口【占位实现】
//
//  现状：
//    run_student_menu / run_teacher_menu 已由 src/business/ 下的真实实现接管；
//    只剩 run_admin_menu 还没有人写（C 负责），暂时留占位，保证项目能链接。
//
//  C 同学：写完 src/extra/admin_menu.cpp 后，把本文件从 CMakeLists.txt
//          的源文件列表里删掉，否则 run_admin_menu 会重复定义，
//          链接报 "multiple definition"。
// ============================================================
#include <iostream>
#include <string>

#include "model.h"
#include "menus.h"

void run_admin_menu(GradeSystem& /*sys*/, Admin& /*adm*/) {
    std::cin.clear();
    std::string line;
    std::getline(std::cin, line);        // 吃掉 main 里 >> 留下的换行

    std::cout << "\n[管理员菜单] 该模块尚未实现（C 负责），当前为占位版本。\n"
              << "按回车返回登录界面...";
    std::getline(std::cin, line);
    std::cout << '\n';
}
