// ============================================================
//  main.cpp 参考实现（给 A 同学，不是 B 的交付物）
//
//  现状：仓库里的 src/main.cpp 只有 int main(){ return 0; }
//  这份按 menus.h 的约定补上：登录循环 + 角色分发 + 首次运行建管理员。
//  直接覆盖 src/main.cpp 即可，编译只需要它 #include "menus.h"。
// ============================================================
#include <iostream>
#include <limits>
#include <memory>
#include <string>

#include "GradeSystem.h"
#include "menus.h"
#include "model.h"

namespace {

// 读一个角色；输入 q 返回 false 表示退出程序
bool choose_role(Role& out) {
    while (true) {
        std::cout << "\n===== 学生成绩管理系统 =====\n"
                  << "  a. 学生登录\n"
                  << "  b. 教师登录\n"
                  << "  c. 管理员登录\n"
                  << "  q. 退出\n"
                  << "请选择: ";
        std::string s;
        if (!(std::cin >> s)) return false;       // EOF / Ctrl+Z
        if (s == "a") { out = Role::Student; return true; }
        if (s == "b") { out = Role::Teacher; return true; }
        if (s == "c") { out = Role::Admin;   return true; }
        if (s == "q") return false;
        std::cout << "无效选择，请重新输入。\n";
    }
}

} // namespace

int main(int argc, char* argv[]) {
    std::cout << std::unitbuf;                    // 每步立即输出，避免管道下不刷新

    // 数据目录：默认当前目录下的 data/，也可用第一个命令行参数指定（与 Qt 版一致）
    const std::string data_dir = (argc > 1) ? argv[1] : "data";

    GradeSystem sys;
    if (!sys.load(data_dir)) {
        std::cout << "数据文件损坏或无法读取（目录：" << data_dir
                  << "）：为避免覆盖原始数据，程序已中止。\n"
                  << "损坏文件已备份为同目录下的 *.bak，修复后重新运行；\n"
                  << "确认要放弃这些数据，删除该数据目录即可重新开始。\n";
        return 1;
    }

    // README §三 承诺的行为：首次运行没有管理员就建一个 admin/admin123
    if (sys.find_admin("admin") == nullptr) {
        auto a = std::make_unique<Admin>();
        a->acc.id   = "admin";
        a->acc.name = "超级管理员";
        a->set_password("admin123");
        if (sys.add_admin(std::move(a)))
            std::cout << "已创建默认管理员：admin / admin123（请尽快改密码）\n";
    }

    while (true) {
        Role role{};
        bool keep = choose_role(role);
        if (!keep) break;

        std::string id, pwd;
        std::cout << "账号: ";
        if (!(std::cin >> id)) break;
        std::cout << "密码: ";
        if (!(std::cin >> pwd)) break;

        User* u = sys.login(role, id, pwd);
        if (u == nullptr) {
            if (sys.is_locked(role, id))
                std::cout << "登录失败：账号已被锁定（连续密码错误），请联系管理员解锁。\n";
            else
                std::cout << "登录失败：账号不存在、密码错误或账号已被禁用。\n";
            continue;
        }
        std::cout << "欢迎，" << u->acc.name << "（" << u->role_name() << "）\n";

        // 登录成功才知道确切类型，所以 dynamic_cast 只出现在这里，业务层不用转
        switch (u->role()) {
            case Role::Student: run_student_menu(sys, *static_cast<Student*>(u)); break;
            case Role::Teacher: run_teacher_menu(sys, *static_cast<Teacher*>(u)); break;
            case Role::Admin:   run_admin_menu  (sys, *static_cast<Admin*>(u));   break;
        }
        std::cout << "已退出登录。\n";
    }

    std::cout << "再见。\n";
    return 0;
}
