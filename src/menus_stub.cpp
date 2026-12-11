// ============================================================
//  menus_stub.cpp —— 三个菜单入口的【占位实现】
//
//  目前的作用：让 main.cpp 里的 run_*_menu 链接通过，项目保持"随时可编译可运行"。
//
//  B 同学：用真实的 run_student_menu / run_teacher_menu 替换下面两个函数
//          （建议新建 src/business/student_menu.cpp、teacher_menu.cpp，
//            再把这个文件从 CMakeLists.txt 里移除）。
//  C 同学：同理替换 run_admin_menu（src/extra/admin_menu.cpp）。
//
//  注意：三个函数只能被定义一次。如果在新文件里实现了它们，
//        必须同时把本文件从 CMakeLists.txt 的源文件列表里删掉，否则链接报
//        "multiple definition"。
// ============================================================
#include <iostream>
#include <string>

#include "model.h"
#include "menus.h"

namespace {

void placeholder(const char* who) {
    std::cin.clear();
    std::string line;
    std::getline(std::cin, line);       // 吃掉 main 里 >> 留下的换行

    std::cout << "\n[" << who << "菜单] 该模块尚未实现，当前为占位版本。\n"
              << "按回车返回登录界面...";
    std::getline(std::cin, line);       // 等用户按回车
    std::cout << '\n';
}

} // namespace

void run_student_menu(GradeSystem& /*sys*/, Student& /*stu*/) { placeholder("学生"); }
void run_teacher_menu(GradeSystem& /*sys*/, Teacher& /*tch*/) { placeholder("教师"); }
void run_admin_menu  (GradeSystem& /*sys*/, Admin&   /*adm*/) { placeholder("管理员"); }
