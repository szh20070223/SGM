#ifndef MENUS_H
#define MENUS_H
// ============================================================
//  menus.h  —— 菜单入口声明（全组唯一契约文件）
//
//  作用：让 main.cpp（A）在不 include 任何业务代码的前提下，
//        调用 B / C 写在 src/ 下的菜单实现。
//
//  规则：
//  1. 签名定稿后【只加不改】。要改，先在群里说，改完全组拉最新。
//  2. 这里只放声明，不放函数体（否则多个 .cpp 重复定义，链接报错）。
//  3. 实现位置：
//       run_student_menu  -> src/business/student_menu.cpp   [B]
//       run_teacher_menu  -> src/business/teacher_menu.cpp   [B]
//       run_admin_menu    -> src/extra/admin_menu.cpp        [C]
// ============================================================

#include "GradeSystem.h"
#include "model.h"

// 学生端菜单：进入后一直循环，用户选择"返回/退出"时函数返回。
// stu   当前登录的学生（引用，调用期间保证有效，不转移所有权）
void run_student_menu(GradeSystem& sys, Student& stu);

// 教师端菜单
void run_teacher_menu(GradeSystem& sys, Teacher& tch);

// 管理员端菜单（C 负责实现）
void run_admin_menu(GradeSystem& sys, Admin& adm);

#endif // MENUS_H
