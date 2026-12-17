// ============================================================
//  admin_menu.cpp —— 管理员端菜单（C 负责 · extra 层）
//
//  - 实现 menus.h 的唯一入口 run_admin_menu(GradeSystem&, Admin&)；
//  - AdminMenu 继承 B 的 Menu（多态考点）；
//  - 只调用 GradeSystem 的公有接口，数据写入后由 A 的方法内部落盘；
//  - 审计日志统一走 sys.append_log / logs / recent_logs，不另建日志文件。
// ============================================================
#include "admin_menu.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

#include "GradeSystem.h"
#include "biz_common.h"
#include "extra/core_compat.h"
#include "extra/security.h"
#include "menus.h"
#include "model.h"
#include "ui.h"

namespace extra {

// ============================================================
//  构造与通用小工具
// ============================================================
AdminMenu::AdminMenu(GradeSystem& sys, std::string admin_id)
    : sys_(sys), admin_id_(std::move(admin_id)) {
    visualizer_.set_precision(1);
}

std::string AdminMenu::trim_copy(const std::string& text) {
    std::size_t begin = 0;
    std::size_t end = text.size();
    while (begin < end && std::isspace(static_cast<unsigned char>(text[begin])) != 0)
        ++begin;
    while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1])) != 0)
        --end;
    return text.substr(begin, end - begin);
}

std::string AdminMenu::lower_ascii(const std::string& text) {
    std::string out = text;
    for (char& ch : out)
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return out;
}

bool AdminMenu::is_valid_id(const std::string& id) {
    if (id.empty() || id.size() > 32) return false;
    for (unsigned char ch : id) {
        if (std::isalnum(ch) == 0 && ch != '_' && ch != '-') return false;
    }
    return true;
}

bool AdminMenu::contains_ci(const std::string& text, const std::string& key) {
    if (key.empty()) return true;
    return lower_ascii(text).find(lower_ascii(key)) != std::string::npos;
}

std::string AdminMenu::role_label(Role role) {
    switch (role) {
        case Role::Student: return "学生";
        case Role::Teacher: return "教师";
        case Role::Admin:   return "管理员";
    }
    return "未知";
}

bool AdminMenu::field_fits(const std::string& text) {
    return text.size() <= 60;
}

std::vector<std::string> AdminMenu::split_tokens(const std::string& text) {
    std::vector<std::string> tokens;
    std::string current;

    auto flush = [&]() {
        const std::string token = trim_copy(current);
        if (!token.empty()) tokens.push_back(token);
        current.clear();
    };
    auto is_delimiter = [](std::uint32_t cp) {
        return cp == 0x20 || cp == 0x09 || cp == 0x0A || cp == 0x0D ||
               cp == ',' || cp == ';' || cp == 0x3001 || cp == 0xFF0C ||
               cp == 0xFF1B;
    };

    for (std::size_t i = 0; i < text.size();) {
        const unsigned char first = static_cast<unsigned char>(text[i]);
        std::size_t length = 1;
        std::uint32_t cp = first;
        if (first >= 0xF0) length = 4;
        else if (first >= 0xE0) length = 3;
        else if (first >= 0xC0) length = 2;

        bool valid = (i + length <= text.size());
        if (valid && length > 1) {
            for (std::size_t k = 1; k < length; ++k) {
                if ((static_cast<unsigned char>(text[i + k]) & 0xC0) != 0x80) {
                    valid = false;
                    break;
                }
            }
        }
        std::size_t step = 1;
        if (!valid) {
            current.push_back(text[i]);
        } else if (length == 1) {
            if (is_delimiter(cp)) flush();
            else current.push_back(text[i]);
        } else {
            cp = (length == 2) ? (first & 0x1F)
                 : (length == 3) ? (first & 0x0F)
                                 : (first & 0x07);
            for (std::size_t k = 1; k < length; ++k)
                cp = (cp << 6) |
                     (static_cast<unsigned char>(text[i + k]) & 0x3F);
            if (is_delimiter(cp)) flush();
            else current.append(text, i, length);
            step = length;
        }
        i += step;
    }
    flush();
    return tokens;
}

std::string AdminMenu::join_list(const std::vector<std::string>& items,
                                 const std::string& separator) {
    std::string out;
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (i > 0) out += separator;
        out += items[i];
    }
    return out;
}

void AdminMenu::print_missing_interface(const std::string& feature,
                                        const std::string& signature) {
    std::cout << "\n  ! 当前 core 还没有 " << feature
              << " 接口，本项暂不可用。\n"
              << "    请 A 在 GradeSystem 中补充：" << signature << "\n"
              << "    完整接口清单见 docs/C-对A的接口清单.md\n";
}

void AdminMenu::append_audit(const std::string& action, const std::string& detail) {
    sys_.append_log(admin_id_, "管理员", action, detail);
}

bool AdminMenu::audit_and_save(const std::string& action, const std::string& detail) {
    append_audit(action, detail);
    if (sys_.save()) return true;
    std::cout << "  ! 日志写入失败（请检查 data/ 目录是否可写）。\n";
    return false;
}

std::string AdminMenu::current_admin_name() {
    Admin* self = sys_.find_admin(admin_id_);
    return self == nullptr ? std::string("（账号已不存在）") : self->acc.name;
}

bool AdminMenu::admin_still_present() {
    Admin* self = sys_.find_admin(admin_id_);
    return self != nullptr && !self->acc.disabled;
}

User* AdminMenu::find_account(Role role, const std::string& id) {
    switch (role) {
        case Role::Student: return sys_.find_student(id);
        case Role::Teacher: return sys_.find_teacher(id);
        case Role::Admin:   return sys_.find_admin(id);
    }
    return nullptr;
}

bool AdminMenu::ask_text(const std::string& prompt, std::string& out,
                         bool allow_empty) {
    std::cout << prompt << std::flush;
    if (!read_line(out)) return false;
    out = trim_copy(out);
    if (out.empty() && !allow_empty) return false;
    return true;
}

bool AdminMenu::ask_text_keep(const std::string& prompt, const std::string& current,
                              bool allow_clear, std::string& out) {
    while (true) {
        std::cout << prompt << " [当前: "
                  << (current.empty() ? std::string("（空）") : current)
                  << "]（回车保留" << (allow_clear ? "，输入 - 清空" : "")
                  << "）: " << std::flush;
        std::string line;
        if (!read_line(line)) return false;
        line = trim_copy(line);
        if (line.empty()) {
            out = current;
            return true;
        }
        if (line == "-") {
            if (allow_clear) {
                out.clear();
                return true;
            }
            std::cout << "  ! 该字段不能清空，请重新输入。\n";
            continue;
        }
        out = line;
        return true;
    }
}

bool AdminMenu::ask_new_password(std::string& out) {
    std::cout << "\n  密码要求：" << PasswordPolicy::description() << "\n";
    while (true) {
        std::string first;
        if (!ask_text("新密码（直接回车取消）: ", first, false)) return false;
        const std::string error = PasswordPolicy::validate(first);
        if (!error.empty()) {
            std::cout << "  ! " << error << "\n";
            continue;
        }
        std::cout << "  密码强度：" << PasswordPolicy::strength_label(first) << "\n";

        std::string second;
        if (!ask_text("再输入一次新密码（直接回车取消）: ", second, false))
            return false;
        if (first != second) {
            std::cout << "  ! 两次输入不一致，请重新输入。\n";
            continue;
        }
        out = first;
        return true;
    }
}

bool AdminMenu::choose_role(Role& out) {
    const int k = ::choose_from("选择账号类型：",
                                {"学生", "教师", "管理员"});
    if (k == 0) return false;
    if (k == 1) out = Role::Student;
    else if (k == 2) out = Role::Teacher;
    else out = Role::Admin;
    return true;
}

ClassChoice AdminMenu::choose_class(bool allow_all, bool allow_unassign) {
    std::vector<std::string> options;
    std::vector<ClassChoice> choices;

    if (allow_all) {
        ClassChoice all;
        all.cancelled = false;
        all.all = true;
        options.push_back("全校（所有班级）");
        choices.push_back(all);
    }
    for (const class_info& c : sys_.classes()) {
        ClassChoice item;
        item.cancelled = false;
        item.class_id = c.class_id;
        std::string label = c.class_name.empty() ? c.class_id : c.class_name;
        if (label != c.class_id) label += " (" + c.class_id + ")";
        label += "  [共 " +
                 std::to_string(sys_.students_of_class(c.class_id).size()) +
                 " 人]";
        options.push_back(label);
        choices.push_back(item);
    }
    if (allow_unassign) {
        ClassChoice unassign;
        unassign.cancelled = false;
        unassign.unassign = true;
        options.push_back("取消分班（置空）");
        choices.push_back(unassign);
    }

    if (options.empty()) {
        std::cout << "\n还没有班级，请先在「班级管理」中创建。\n";
        ::pause();
        return ClassChoice{};
    }

    const int k = ::choose_from("选择班级：", options);
    if (k == 0) return ClassChoice{};
    return choices[static_cast<std::size_t>(k) - 1];
}

std::string AdminMenu::choose_exam(const std::vector<Student*>& students,
                                   bool allow_new) {
    const std::vector<std::string> exams = collect_exam_names(students);
    if (exams.empty() && !allow_new) {
        std::cout << "这些学生还没有任何考试记录。\n";
        ::pause();
        return "";
    }

    std::vector<std::string> options = exams;
    if (allow_new) options.push_back("＋ 新建考试");
    const int k = ::choose_from("选择考试：", options);
    if (k == 0) return "";

    if (allow_new && k == static_cast<int>(options.size())) {
        std::string name;
        if (!ask_text("新考试名称（如 期中 / 期末，直接回车取消）: ", name, false))
            return "";
        if (!field_fits(name)) {
            std::cout << "  ! 考试名称过长（最多 60 字节）。\n";
            return "";
        }
        return name;
    }
    return exams[static_cast<std::size_t>(k) - 1];
}

std::string AdminMenu::choose_subject(const std::vector<Student*>& students,
                                      const std::string& exam_name) {
    std::vector<std::string> subjects =
        merge_subjects(sys_.subjects(), subjects_in_exam(students, exam_name));
    std::vector<std::string> options = subjects;
    options.push_back("＋ 手动输入科目");
    const int k = ::choose_from("选择科目：", options);
    if (k == 0) return "";
    if (k == static_cast<int>(options.size())) {
        std::string subject;
        if (!ask_text("科目名称（直接回车取消）: ", subject, false)) return "";
        if (!field_fits(subject)) {
            std::cout << "  ! 科目名称过长（最多 60 字节）。\n";
            return "";
        }
        return subject;
    }
    return subjects[static_cast<std::size_t>(k) - 1];
}

Student* AdminMenu::pick_student() {
    std::vector<Student*> all;
    for (const auto& p : sys_.all_students())
        if (p) all.push_back(p.get());
    if (all.empty()) {
        std::cout << "\n还没有学生账号。\n";
        ::pause();
        return nullptr;
    }

    std::string keyword;
    if (!ask_text("输入学号或姓名的部分内容（直接回车列出全部）: ", keyword, true))
        return nullptr;

    std::vector<Student*> matched;
    for (Student* s : all)
        if (contains_ci(s->acc.id, keyword) || contains_ci(s->acc.name, keyword))
            matched.push_back(s);

    if (matched.empty()) {
        std::cout << "没有匹配 \"" << keyword << "\" 的学生。\n";
        ::pause();
        return nullptr;
    }
    if (matched.size() == 1) {
        std::cout << "匹配到 1 人：" << matched.front()->acc.id << "  "
                  << matched.front()->acc.name << "\n";
        return matched.front();
    }

    std::vector<std::string> labels;
    labels.reserve(matched.size());
    for (const Student* s : matched)
        labels.push_back(s->acc.id + "  " + s->acc.name);
    const int k = ::choose_from("匹配到 " + std::to_string(matched.size()) +
                                    " 人，请选择：",
                                labels);
    if (k == 0) return nullptr;
    return matched[static_cast<std::size_t>(k) - 1];
}

Teacher* AdminMenu::pick_teacher() {
    std::vector<Teacher*> all;
    for (const auto& p : sys_.all_teachers())
        if (p) all.push_back(p.get());
    if (all.empty()) {
        std::cout << "\n还没有教师账号。\n";
        ::pause();
        return nullptr;
    }

    std::string keyword;
    if (!ask_text("输入工号或姓名的部分内容（直接回车列出全部）: ", keyword, true))
        return nullptr;

    std::vector<Teacher*> matched;
    for (Teacher* t : all)
        if (contains_ci(t->acc.id, keyword) || contains_ci(t->acc.name, keyword))
            matched.push_back(t);

    if (matched.empty()) {
        std::cout << "没有匹配 \"" << keyword << "\" 的教师。\n";
        ::pause();
        return nullptr;
    }
    if (matched.size() == 1) {
        std::cout << "匹配到 1 人：" << matched.front()->acc.id << "  "
                  << matched.front()->acc.name << "\n";
        return matched.front();
    }

    std::vector<std::string> labels;
    labels.reserve(matched.size());
    for (const Teacher* t : matched)
        labels.push_back(t->acc.id + "  " + t->acc.name);
    const int k = ::choose_from("匹配到 " + std::to_string(matched.size()) +
                                    " 人，请选择：",
                                labels);
    if (k == 0) return nullptr;
    return matched[static_cast<std::size_t>(k) - 1];
}

bool AdminMenu::load_admin_list(std::vector<Admin*>& admins, bool print_missing) {
    const bool supported = core_compat::collect_admins(sys_, admins);
    if (!supported) {
        admins.clear();
        if (print_missing) {
            print_missing_interface(
                "管理员列表 all_admins()",
                "const std::vector<std::unique_ptr<Admin>>& all_admins() const;");
        }
        return false;
    }
    std::sort(admins.begin(), admins.end(),
              [](const Admin* a, const Admin* b) {
                  return a->acc.id < b->acc.id;
              });
    return true;
}

Admin* AdminMenu::pick_admin() {
    std::vector<Admin*> admins;
    if (load_admin_list(admins, false)) {
        if (admins.empty()) {
            std::cout << "\n还没有管理员账号。\n";
            ::pause();
            return nullptr;
        }
        std::vector<std::string> labels;
        labels.reserve(admins.size());
        for (const Admin* a : admins)
            labels.push_back(a->acc.id + "  " + a->acc.name);
        const int k = ::choose_from("选择管理员：", labels);
        if (k == 0) return nullptr;
        return admins[static_cast<std::size_t>(k) - 1];
    }

    std::string id;
    if (!ask_text("管理员账号（直接回车取消）: ", id, false)) return nullptr;
    Admin* a = sys_.find_admin(id);
    if (a == nullptr) {
        std::cout << "  ! 管理员账号不存在：" << id << "\n";
        ::pause();
    }
    return a;
}

std::vector<std::string> AdminMenu::read_id_list(const std::string& what) {
    std::string line;
    if (!ask_text("输入" + what +
                      "（多个用空格、逗号或分号分隔；直接回车取消）: ",
                  line, true))
        return {};
    if (line.empty()) return {};

    std::vector<std::string> ids;
    for (const std::string& token : split_tokens(line)) {
        if (token.empty()) continue;
        if (std::find(ids.begin(), ids.end(), token) == ids.end())
            ids.push_back(token);
    }
    return ids;
}

bool AdminMenu::prompt_log_filter(LogFilter& filter) {
    LogFilter temp;

    if (!ask_text("关键字（可空，搜索时间/账号/角色/动作/详情）: ",
                  temp.keyword, true))
        return false;
    if (!ask_text("账号（可空，支持部分匹配）: ", temp.account, true))
        return false;

    auto ask_time = [&](const std::string& prompt, std::string& out) -> bool {
        while (true) {
            if (!ask_text(prompt, out, true)) return false;
            if (out.empty() || LogCenter::valid_time_bound(out)) return true;
            std::cout << "  ! 时间格式应为 YYYY-MM-DD 或 YYYY-MM-DD HH:MM:SS。\n";
        }
    };
    if (!ask_time("起始时间（可空，格式 YYYY-MM-DD[ HH:MM:SS]）: ", temp.from))
        return false;
    if (!ask_time("截止时间（可空，格式 YYYY-MM-DD[ HH:MM:SS]）: ", temp.to))
        return false;

    if (!LogCenter::valid_range(temp.from, temp.to)) {
        std::cout << "  ! 起始时间不能晚于截止时间。\n";
        return false;
    }
    filter = temp;
    return true;
}

void AdminMenu::reset_account_password(Role role, const std::string& id,
                                       const std::string& account_label) {
    std::string new_password;
    if (!ask_new_password(new_password)) return;

    append_audit("reset_password", "重置" + account_label + "的密码");
    if (sys_.reset_password(role, id, new_password))
        std::cout << "  √ 已重置" << account_label << "的密码。\n";
    else
        std::cout << "  ! 重置失败：账号不存在或无法写入数据。\n";
}

// ============================================================
//  学生 / 教师账号共用的批量操作
// ============================================================
void AdminMenu::delete_accounts_flow(Role role) {
    const std::string label = role_label(role);
    const std::string what = (role == Role::Student) ? "学号" : "教师工号";
    const std::vector<std::string> ids = read_id_list(what);
    if (ids.empty()) return;

    std::vector<std::string> missing;
    for (const std::string& id : ids)
        if (find_account(role, id) == nullptr) missing.push_back(id);
    if (!missing.empty()) {
        std::cout << "  ! 以下账号不存在，本批未删除任何账号："
                  << join_list(missing, "、") << "\n";
        ::pause();
        return;
    }

    std::string question = "确定删除这 " + std::to_string(ids.size()) + " 个" +
                           label + "账号？此操作不可恢复";
    if (role == Role::Teacher)
        question += "（其班主任引用会自动清空）";
    question += "？";
    if (!::ask_yes_no(question, false)) {
        std::cout << "已取消。\n";
        ::pause();
        return;
    }

    append_audit("delete_account",
                 "批量删除" + label + "账号：" + join_list(ids, ","));
    std::size_t removed = 0;
    for (const std::string& id : ids) {
        const bool ok = (role == Role::Student)
                            ? sys_.remove_student(id)
                            : sys_.remove_teacher(id);
        if (ok) ++removed;
    }
    std::cout << "  √ 已删除 " << removed << " 个" << label << "账号。\n";
    ::pause();
}

void AdminMenu::set_accounts_disabled_flow(Role role) {
    const std::string label = role_label(role);
    const std::string what = (role == Role::Student) ? "学号" : "教师工号";
    const std::vector<std::string> ids = read_id_list(what);
    if (ids.empty()) return;

    std::vector<std::string> missing;
    for (const std::string& id : ids)
        if (find_account(role, id) == nullptr) missing.push_back(id);
    if (!missing.empty()) {
        std::cout << "  ! 以下账号不存在，本批未修改任何账号："
                  << join_list(missing, "、") << "\n";
        ::pause();
        return;
    }

    const int action = ::choose_from("选择操作：",
                                     {"禁用这些账号", "启用这些账号"});
    if (action == 0) return;
    const bool disabled = (action == 1);

    std::vector<std::string> changed;
    for (const std::string& id : ids) {
        User* user = find_account(role, id);
        if (user != nullptr && user->acc.disabled != disabled)
            changed.push_back(id);
    }
    if (changed.empty()) {
        std::cout << "这些账号已经是目标状态，无需修改。\n";
        ::pause();
        return;
    }

    if (!::ask_yes_no("确定" + std::string(disabled ? "禁用" : "启用") + "这 " +
                          std::to_string(changed.size()) + " 个" + label +
                          "账号？",
                      false)) {
        std::cout << "已取消。\n";
        ::pause();
        return;
    }

    append_audit(disabled ? "disable_account" : "enable_account",
                 std::string(disabled ? "禁用" : "启用") + label +
                     "账号：" + join_list(changed, ","));
    std::size_t changed_count = 0;
    for (const std::string& id : changed)
        if (sys_.set_disabled(role, id, disabled)) ++changed_count;

    std::cout << "  √ 已" << (disabled ? "禁用" : "启用") << " "
              << changed_count << " 个" << label << "账号。\n";
    ::pause();
}

// ============================================================
//  一级菜单
// ============================================================
void AdminMenu::show() {
    while (!exit_requested_) {
        hr();
        std::cout << "【" << title() << "】 " << current_admin_name()
                  << "（" << admin_id_ << "）\n";
        hr();
        std::cout << " 当前数据：学生 " << sys_.all_students().size()
                  << " 人，教师 " << sys_.all_teachers().size()
                  << " 人，班级 " << sys_.classes().size()
                  << " 个，科目 " << sys_.subjects().size()
                  << " 个，日志 " << sys_.logs().size() << " 条\n";
        std::cout << "  1. 学生账号管理\n"
                     "  2. 教师账号管理\n"
                     "  3. 管理员账号管理\n"
                     "  4. 班级管理\n"
                     "  5. 科目管理\n"
                     "  6. 成绩管理\n"
                     "  7. 批量导入 / 导出\n"
                     "  8. 统计与可视化\n"
                     "  9. 操作日志\n"
                     " 10. 数据备份与恢复\n"
                     " 11. 账号安全（解锁 / 重置密码）\n"
                     "  0. 退出登录\n";
        int choice = 0;
        if (!::ask_int("请选择: ", choice)) break;

        switch (choice) {
            case 1: menu_students(); break;
            case 2: menu_teachers(); break;
            case 3: menu_admins();   break;
            case 4: menu_classes();  break;
            case 5: menu_subjects(); break;
            case 6: menu_scores();   break;
            case 7: menu_import_export(); break;
            case 8: menu_stats();    break;
            case 9: menu_logs();     break;
            case 10: menu_backup();  break;
            case 11: menu_security(); break;
            case 0: return;
            default: std::cout << "  ! 没有这个选项。\n"; break;
        }
        if (exit_requested_) break;
    }
}

void AdminMenu::menu_students() {
    while (true) {
        hr();
        std::cout << "【学生账号管理】\n";
        hr();
        std::cout << "  1. 学生账号列表\n"
                     "  2. 新建学生账号\n"
                     "  3. 批量新建学生账号（交互录入）\n"
                     "  4. 删除学生账号（可多个）\n"
                     "  5. 禁用 / 启用学生账号（可多个）\n"
                     "  6. 重置学生密码\n"
                     "  7. 学生分班（可多个学号）\n"
                     "  8. 修改学生资料\n"
                     "  0. 返回\n";
        int choice = 0;
        if (!::ask_int("请选择: ", choice)) return;
        switch (choice) {
            case 1: list_students(); break;
            case 2: create_student(); break;
            case 3: batch_create_students(); break;
            case 4: delete_accounts_flow(Role::Student); break;
            case 5: set_accounts_disabled_flow(Role::Student); break;
            case 6: reset_student_password(); break;
            case 7: assign_student_class(); break;
            case 8: edit_student_profile(); break;
            case 0: return;
            default: std::cout << "  ! 没有这个选项。\n"; break;
        }
    }
}

void AdminMenu::menu_teachers() {
    while (true) {
        hr();
        std::cout << "【教师账号管理】\n";
        hr();
        std::cout << "  1. 教师账号列表\n"
                     "  2. 新建教师账号\n"
                     "  3. 批量新建教师账号\n"
                     "  4. 删除教师账号（可多个）\n"
                     "  5. 禁用 / 启用教师账号（可多个）\n"
                     "  6. 修改教师资料\n"
                     "  7. 设置任教科目\n"
                     "  8. 添加任教班级\n"
                     "  9. 移除任教班级\n"
                     " 10. 重置教师密码\n"
                     "  0. 返回\n";
        int choice = 0;
        if (!::ask_int("请选择: ", choice)) return;
        switch (choice) {
            case 1: list_teachers(); break;
            case 2: create_teacher(); break;
            case 3: batch_create_teachers(); break;
            case 4: delete_accounts_flow(Role::Teacher); break;
            case 5: set_accounts_disabled_flow(Role::Teacher); break;
            case 6: edit_teacher_profile(); break;
            case 7: set_teacher_subjects(); break;
            case 8: add_teacher_class(); break;
            case 9: remove_teacher_class(); break;
            case 10: reset_teacher_password(); break;
            case 0: return;
            default: std::cout << "  ! 没有这个选项。\n"; break;
        }
    }
}

void AdminMenu::menu_admins() {
    while (true) {
        hr();
        std::cout << "【管理员账号管理】\n";
        hr();
        std::cout << "  1. 管理员账号列表\n"
                     "  2. 新建管理员账号\n"
                     "  3. 删除管理员账号\n"
                     "  0. 返回\n";
        int choice = 0;
        if (!::ask_int("请选择: ", choice)) return;
        switch (choice) {
            case 1: list_admins(); break;
            case 2: create_admin(); break;
            case 3: delete_admin(); break;
            case 0: return;
            default: std::cout << "  ! 没有这个选项。\n"; break;
        }
    }
}

// ============================================================
//  学生账号
// ============================================================
void AdminMenu::list_students() {
    std::cout << "\n" << exporter_.student_list_report(sys_, "");
    ::pause();
}

void AdminMenu::create_student() {
    std::string id;
    if (!ask_text("学号（登录账号，字母/数字/_/-，1~32 位；直接回车取消）: ",
                  id, false))
        return;
    if (!is_valid_id(id)) {
        std::cout << "  ! 学号格式不合法。\n";
        ::pause();
        return;
    }
    if (sys_.find_student(id) != nullptr) {
        std::cout << "  ! 学号已存在：" << id << "\n";
        ::pause();
        return;
    }

    std::string name;
    if (!ask_text("姓名（直接回车取消）: ", name, false)) return;
    if (!field_fits(name)) {
        std::cout << "  ! 姓名过长（最多 60 字节）。\n";
        ::pause();
        return;
    }

    std::cout << "以下资料可留空。\n";
    std::string gender, grade, phone;
    if (!ask_text("性别（可空）: ", gender, true)) return;
    if (!ask_text("年级（可空）: ", grade, true)) return;
    if (!ask_text("电话（可空）: ", phone, true)) return;
    if (!field_fits(gender) || !field_fits(grade) || !field_fits(phone)) {
        std::cout << "  ! 输入过长（每个字段最多 60 字节）。\n";
        ::pause();
        return;
    }

    const ClassChoice choice = choose_class(false, true);
    if (choice.cancelled) return;

    std::string password;
    if (!ask_new_password(password)) return;

    auto student = std::make_unique<Student>();
    student->acc.id = id;
    student->acc.name = name;
    student->acc.pwd = password;   // add_student 内部会转成加盐哈希
    student->gender = gender;
    student->grade = grade;
    student->class_id = choice.unassign ? std::string() : choice.class_id;
    student->phone = phone;

    append_audit("create_student", "新建学生账号 " + id + "（" + name + "）");
    if (sys_.add_student(std::move(student))) {
        std::cout << "  √ 已创建学生账号 " << id << "。\n";
    } else {
        std::cout << "  ! 创建失败（学号重复或数据无法写入）。\n";
    }
    ::pause();
}

void AdminMenu::batch_create_students() {
    int count = 0;
    if (!::ask_int("要批量新建几名学生（1~200）: ", count)) return;
    if (count < 1 || count > 200) {
        std::cout << "  ! 人数必须在 1~200 之间。\n";
        ::pause();
        return;
    }

    std::string common_password;
    if (!ask_new_password(common_password)) return;

    std::vector<Student> batch;
    std::unordered_set<std::string> seen;
    for (int i = 0; i < count; ++i) {
        std::cout << "\n-- 第 " << (i + 1) << "/" << count << " 个学生 --\n";
        std::string id;
        if (!ask_text("学号（直接回车取消整批）: ", id, false)) {
            std::cout << "已取消，未导入任何学生。\n";
            ::pause();
            return;
        }
        if (!is_valid_id(id)) {
            std::cout << "  ! 学号格式不合法；本批未导入任何学生。\n";
            ::pause();
            return;
        }
        if (sys_.find_student(id) != nullptr || seen.count(id) != 0) {
            std::cout << "  ! 学号已存在或本批重复：" << id
                      << "；本批未导入任何学生。\n";
            ::pause();
            return;
        }
        seen.insert(id);

        std::string name;
        if (!ask_text("姓名（直接回车取消整批）: ", name, false)) {
            std::cout << "已取消，未导入任何学生。\n";
            ::pause();
            return;
        }
        if (!field_fits(name)) {
            std::cout << "  ! 姓名过长；本批未导入任何学生。\n";
            ::pause();
            return;
        }

        std::string gender, grade, phone;
        if (!ask_text("性别（可空）: ", gender, true)) return;
        if (!ask_text("年级（可空）: ", grade, true)) return;
        if (!ask_text("电话（可空）: ", phone, true)) return;
        if (!field_fits(gender) || !field_fits(grade) || !field_fits(phone)) {
            std::cout << "  ! 输入过长；本批未导入任何学生。\n";
            ::pause();
            return;
        }

        const ClassChoice choice = choose_class(false, true);
        if (choice.cancelled) {
            std::cout << "已取消，未导入任何学生。\n";
            ::pause();
            return;
        }

        Student student;
        student.acc.id = id;
        student.acc.name = name;
        student.acc.pwd = common_password;
        student.gender = gender;
        student.grade = grade;
        student.class_id = choice.unassign ? std::string() : choice.class_id;
        student.phone = phone;
        batch.push_back(std::move(student));
    }

    append_audit("create_students_batch",
                 "批量新建学生账号 " + std::to_string(batch.size()) + " 个");
    ImportResult result;
    if (sys_.import_students_batch(batch, result, false)) {
        std::cout << "  √ 已批量创建 " << result.imported << " 个学生账号。\n";
    } else {
        std::cout << "  ! 批量创建失败，未写入任何学生。\n";
        for (const import_error& e : result.errors)
            std::cout << "    第 " << (e.index + 1) << " 条："
                      << (e.key.empty() ? std::string() : e.key + " ")
                      << e.reason << "\n";
    }
    ::pause();
}

void AdminMenu::reset_student_password() {
    Student* student = pick_student();
    if (student == nullptr) return;
    reset_account_password(Role::Student, student->acc.id,
                           "学生 " + student->acc.id);
    ::pause();
}

void AdminMenu::assign_student_class() {
    const ClassChoice choice = choose_class(false, true);
    if (choice.cancelled) return;

    const std::vector<std::string> ids = read_id_list("学号");
    if (ids.empty()) return;

    std::vector<std::string> missing;
    for (const std::string& id : ids)
        if (sys_.find_student(id) == nullptr) missing.push_back(id);
    if (!missing.empty()) {
        std::cout << "  ! 以下学号不存在，本批未修改任何学生："
                  << join_list(missing, "、") << "\n";
        ::pause();
        return;
    }

    const std::string target = choice.unassign
                                   ? "取消分班"
                                   : class_label(sys_, choice.class_id) +
                                         " (" + choice.class_id + ")";
    if (!::ask_yes_no("确定将 " + std::to_string(ids.size()) + " 名学生" +
                          (choice.unassign ? "取消分班" : "分到 " + target) +
                          "？",
                      true)) {
        std::cout << "已取消。\n";
        ::pause();
        return;
    }

    append_audit("set_student_class",
                 (choice.unassign ? std::string("取消分班：")
                                  : "分班到 " + target + "：") +
                     join_list(ids, ","));
    std::size_t changed = 0;
    for (const std::string& id : ids)
        if (sys_.set_student_class(id, choice.class_id)) ++changed;
    std::cout << "  √ 已修改 " << changed << " 名学生的班级。\n";
    ::pause();
}

void AdminMenu::edit_student_profile() {
    Student* student = pick_student();
    if (student == nullptr) return;

    std::string name, gender, grade, phone;
    if (!ask_text_keep("姓名", student->acc.name, false, name)) return;
    if (!ask_text_keep("性别", student->gender, true, gender)) return;
    if (!ask_text_keep("年级", student->grade, true, grade)) return;
    if (!ask_text_keep("电话", student->phone, true, phone)) return;

    if (!field_fits(name) || !field_fits(gender) || !field_fits(grade) ||
        !field_fits(phone)) {
        std::cout << "  ! 输入过长（每个字段最多 60 字节）。\n";
        ::pause();
        return;
    }
    if (name.empty()) {
        std::cout << "  ! 姓名不能为空。\n";
        ::pause();
        return;
    }
    if (name == student->acc.name && gender == student->gender &&
        grade == student->grade && phone == student->phone) {
        std::cout << "没有修改。\n";
        ::pause();
        return;
    }
    if (!::ask_yes_no("确认保存这些修改？", true)) {
        std::cout << "已取消。\n";
        ::pause();
        return;
    }

    append_audit("edit_student",
                 "修改学生资料：" + student->acc.id);
    if (sys_.update_student_profile(student->acc.id, name, gender, grade, phone))
        std::cout << "  √ 学生资料已保存。\n";
    else
        std::cout << "  ! 保存失败。\n";
    ::pause();
}

// ============================================================
//  教师账号
// ============================================================
void AdminMenu::list_teachers() {
    std::vector<Teacher*> teachers;
    for (const auto& p : sys_.all_teachers())
        if (p) teachers.push_back(p.get());
    std::sort(teachers.begin(), teachers.end(),
              [](const Teacher* a, const Teacher* b) {
                  return a->acc.id < b->acc.id;
              });

    std::cout << "\n==================== 教师账号列表 ====================\n";
    if (teachers.empty()) {
        std::cout << "（还没有教师账号）\n";
        ::pause();
        return;
    }

    struct Row {
        std::string id, name, status, subjects, classes, head;
    };
    std::vector<Row> rows;
    for (const Teacher* t : teachers) {
        Row row;
        row.id = t->acc.id;
        row.name = t->acc.name.empty() ? "-" : t->acc.name;
        row.status = t->acc.disabled ? "已禁用" : "正常";
        row.subjects = t->subjects.empty() ? "-" : join_list(t->subjects, ",");
        std::vector<std::string> class_labels;
        for (const std::string& cid : t->teach_class_ids)
            class_labels.push_back(class_label(sys_, cid));
        row.classes = class_labels.empty() ? "-" : join_list(class_labels, ",");
        std::vector<std::string> head_labels;
        for (const class_info& c : sys_.classes())
            if (c.head_teacher_id == t->acc.id)
                head_labels.push_back(class_label(sys_, c.class_id));
        row.head = head_labels.empty() ? "-" : join_list(head_labels, ",");
        rows.push_back(std::move(row));
    }

    const std::array<std::string, 6> header = {
        "工号", "姓名", "状态", "任教科目", "任教班级", "班主任班级"};
    std::array<std::size_t, 6> widths{};
    for (std::size_t i = 0; i < header.size(); ++i)
        widths[i] = disp_width(header[i]);
    for (const Row& row : rows) {
        widths[0] = std::max(widths[0], disp_width(row.id));
        widths[1] = std::max(widths[1], disp_width(row.name));
        widths[2] = std::max(widths[2], disp_width(row.status));
        widths[3] = std::max(widths[3], disp_width(row.subjects));
        widths[4] = std::max(widths[4], disp_width(row.classes));
        widths[5] = std::max(widths[5], disp_width(row.head));
    }

    auto print_row = [&](const std::array<std::string, 6>& cells) {
        for (std::size_t i = 0; i < cells.size(); ++i) {
            if (i > 0) std::cout << "  ";
            std::cout << pad_right(cells[i], widths[i]);
        }
        std::cout << '\n';
    };
    print_row(header);
    std::size_t line_width = 0;
    for (std::size_t i = 0; i < widths.size(); ++i)
        line_width += widths[i] + (i > 0 ? 2 : 0);
    std::cout << std::string(line_width, '-') << '\n';
    for (const Row& row : rows)
        print_row({row.id, row.name, row.status, row.subjects, row.classes,
                   row.head});
    std::cout << "======================================================\n";
    ::pause();
}

void AdminMenu::create_teacher() {
    std::string id;
    if (!ask_text("教师工号（登录账号，字母/数字/_/-，1~32 位；直接回车取消）: ",
                  id, false))
        return;
    if (!is_valid_id(id)) {
        std::cout << "  ! 工号格式不合法。\n";
        ::pause();
        return;
    }
    if (sys_.find_teacher(id) != nullptr) {
        std::cout << "  ! 教师工号已存在：" << id << "\n";
        ::pause();
        return;
    }

    std::string name;
    if (!ask_text("姓名（直接回车取消）: ", name, false)) return;
    if (!field_fits(name)) {
        std::cout << "  ! 姓名过长（最多 60 字节）。\n";
        ::pause();
        return;
    }

    std::string password;
    if (!ask_new_password(password)) return;

    auto teacher = std::make_unique<Teacher>();
    teacher->acc.id = id;
    teacher->acc.name = name;
    teacher->acc.pwd = password;

    append_audit("create_teacher", "新建教师账号 " + id + "（" + name + "）");
    if (sys_.add_teacher(std::move(teacher)))
        std::cout << "  √ 已创建教师账号 " << id << "。\n";
    else
        std::cout << "  ! 创建失败（工号重复或数据无法写入）。\n";
    ::pause();
}

void AdminMenu::batch_create_teachers() {
    int count = 0;
    if (!::ask_int("要批量新建几名教师（1~100）: ", count)) return;
    if (count < 1 || count > 100) {
        std::cout << "  ! 人数必须在 1~100 之间。\n";
        ::pause();
        return;
    }
    std::string common_password;
    if (!ask_new_password(common_password)) return;

    struct Pending {
        std::string id;
        std::string name;
    };
    std::vector<Pending> pending;
    std::unordered_set<std::string> seen;
    for (int i = 0; i < count; ++i) {
        std::cout << "\n-- 第 " << (i + 1) << "/" << count << " 个教师 --\n";
        std::string id, name;
        if (!ask_text("工号（直接回车取消整批）: ", id, false) ||
            !is_valid_id(id) || sys_.find_teacher(id) != nullptr ||
            seen.count(id) != 0) {
            std::cout << "  ! 工号无效 / 已存在 / 本批重复；本批未创建任何教师。\n";
            ::pause();
            return;
        }
        seen.insert(id);
        if (!ask_text("姓名（直接回车取消整批）: ", name, false) ||
            !field_fits(name)) {
            std::cout << "  ! 姓名无效；本批未创建任何教师。\n";
            ::pause();
            return;
        }
        pending.push_back({id, name});
    }

    append_audit("create_teachers_batch",
                 "批量新建教师账号 " + std::to_string(pending.size()) + " 个");
    std::size_t created = 0;
    for (const Pending& p : pending) {
        auto teacher = std::make_unique<Teacher>();
        teacher->acc.id = p.id;
        teacher->acc.name = p.name;
        teacher->acc.pwd = common_password;
        if (sys_.add_teacher(std::move(teacher))) ++created;
    }
    std::cout << "  √ 已批量创建 " << created << " 个教师账号。\n";
    ::pause();
}

void AdminMenu::edit_teacher_profile() {
    Teacher* teacher = pick_teacher();
    if (teacher == nullptr) return;

    std::string name;
    if (!ask_text_keep("姓名", teacher->acc.name, false, name)) return;
    if (!field_fits(name)) {
        std::cout << "  ! 姓名过长（最多 60 字节）。\n";
        ::pause();
        return;
    }
    if (name == teacher->acc.name) {
        std::cout << "没有修改。\n";
        ::pause();
        return;
    }
    if (!::ask_yes_no("确认保存这些修改？", true)) {
        std::cout << "已取消。\n";
        ::pause();
        return;
    }

    append_audit("edit_teacher", "修改教师资料：" + teacher->acc.id);
    if (sys_.update_teacher_profile(teacher->acc.id, name))
        std::cout << "  √ 教师资料已保存。\n";
    else
        std::cout << "  ! 保存失败。\n";
    ::pause();
}

void AdminMenu::set_teacher_subjects() {
    Teacher* teacher = pick_teacher();
    if (teacher == nullptr) return;

    std::cout << "当前任教科目：";
    if (teacher->subjects.empty()) std::cout << "（空）";
    else std::cout << join_list(teacher->subjects, "、");
    std::cout << "\n";

    std::string line;
    if (!ask_text("新的任教科目（空格/逗号分隔；输入 - 清空；直接回车取消）: ",
                  line, true))
        return;
    if (line.empty()) return;

    std::vector<std::string> subjects;
    if (line != "-") subjects = split_tokens(line);
    if (!subjects.empty()) {
        bool too_long = false;
        for (const std::string& s : subjects)
            if (!field_fits(s)) too_long = true;
        if (too_long) {
            std::cout << "  ! 有科目名称过长（最多 60 字节）。\n";
            ::pause();
            return;
        }
    }

    append_audit("set_teacher_subjects",
                 "设置教师任教科目：" + teacher->acc.id + " -> " +
                     (subjects.empty() ? std::string("（空）")
                                       : join_list(subjects, ",")));
    if (sys_.set_teacher_subjects(teacher->acc.id, subjects))
        std::cout << "  √ 任教科目已保存。\n";
    else
        std::cout << "  ! 保存失败。\n";
    ::pause();
}

void AdminMenu::add_teacher_class() {
    Teacher* teacher = pick_teacher();
    if (teacher == nullptr) return;

    const ClassChoice choice = choose_class(false, false);
    if (choice.cancelled) return;

    if (std::find(teacher->teach_class_ids.begin(),
                  teacher->teach_class_ids.end(),
                  choice.class_id) != teacher->teach_class_ids.end()) {
        std::cout << "该教师已经在任教班级 " << class_label(sys_, choice.class_id)
                  << " 中。\n";
        ::pause();
        return;
    }

    append_audit("add_teacher_class",
                 "设置教师任教班级：" + teacher->acc.id + " + " +
                     choice.class_id);
    if (sys_.add_teacher_class(teacher->acc.id, choice.class_id))
        std::cout << "  √ 已添加任教班级 "
                  << class_label(sys_, choice.class_id) << "。\n";
    else
        std::cout << "  ! 添加失败。\n";
    ::pause();
}

void AdminMenu::remove_teacher_class() {
    Teacher* teacher = pick_teacher();
    if (teacher == nullptr) return;

    if (teacher->teach_class_ids.empty()) {
        std::cout << "该教师还没有配置任教班级。\n";
        ::pause();
        return;
    }
    std::vector<std::string> labels;
    for (const std::string& cid : teacher->teach_class_ids)
        labels.push_back(class_label(sys_, cid) + " (" + cid + ")");
    const int k = ::choose_from("选择要移除的任教班级：", labels);
    if (k == 0) return;
    const std::string cid = teacher->teach_class_ids[static_cast<std::size_t>(k) - 1];

    append_audit("remove_teacher_class",
                 "移除教师任教班级：" + teacher->acc.id + " - " + cid);
    if (sys_.remove_teacher_class(teacher->acc.id, cid))
        std::cout << "  √ 已移除任教班级 " << class_label(sys_, cid) << "。\n";
    else
        std::cout << "  ! 移除失败。\n";
    ::pause();
}

void AdminMenu::reset_teacher_password() {
    Teacher* teacher = pick_teacher();
    if (teacher == nullptr) return;
    reset_account_password(Role::Teacher, teacher->acc.id,
                           "教师 " + teacher->acc.id);
    ::pause();
}

// ============================================================
//  管理员账号
// ============================================================
void AdminMenu::list_admins() {
    std::vector<Admin*> admins;
    if (!load_admin_list(admins, true)) {
        if (Admin* self = sys_.find_admin(admin_id_))
            std::cout << "  当前登录管理员：" << self->acc.id << "  "
                      << self->acc.name << "\n";
        ::pause();
        return;
    }

    std::cout << "\n==================== 管理员账号列表 ====================\n";
    std::cout << pad_right("账号", 16) << pad_right("姓名", 14)
              << pad_right("状态", 8) << "备注\n";
    for (const Admin* a : admins) {
        std::cout << pad_right(a->acc.id, 16)
                  << pad_right(a->acc.name.empty() ? "-" : a->acc.name, 14)
                  << pad_right(a->acc.disabled ? "已禁用" : "正常", 8)
                  << (a->acc.id == admin_id_ ? "当前登录" : "") << "\n";
    }
    std::cout << "共 " << admins.size() << " 个管理员\n";
    ::pause();
}

void AdminMenu::create_admin() {
    std::string id;
    if (!ask_text("新管理员账号（字母/数字/_/-，1~32 位；直接回车取消）: ",
                  id, false))
        return;
    if (!is_valid_id(id)) {
        std::cout << "  ! 账号格式不合法。\n";
        ::pause();
        return;
    }
    if (sys_.find_admin(id) != nullptr) {
        std::cout << "  ! 管理员账号已存在：" << id << "\n";
        ::pause();
        return;
    }
    std::string name;
    if (!ask_text("姓名（直接回车取消）: ", name, false)) return;
    if (!field_fits(name)) {
        std::cout << "  ! 姓名过长（最多 60 字节）。\n";
        ::pause();
        return;
    }
    std::string password;
    if (!ask_new_password(password)) return;

    auto admin = std::make_unique<Admin>();
    admin->acc.id = id;
    admin->acc.name = name;
    admin->acc.pwd = password;

    append_audit("create_admin", "新建管理员账号 " + id + "（" + name + "）");
    if (sys_.add_admin(std::move(admin)))
        std::cout << "  √ 已创建管理员账号 " << id << "。\n";
    else
        std::cout << "  ! 创建失败。\n";
    ::pause();
}

void AdminMenu::delete_admin() {
    std::string id;
    if (!ask_text("要删除的管理员账号（直接回车取消）: ", id, false)) return;
    Admin* target = sys_.find_admin(id);
    if (target == nullptr) {
        std::cout << "  ! 管理员账号不存在：" << id << "\n";
        ::pause();
        return;
    }
    if (id == admin_id_) {
        std::cout << "  ! 不能删除当前登录的管理员账号。\n";
        ::pause();
        return;
    }
    if (!::ask_yes_no("确定删除管理员账号 " + id +
                          "？系统至少需要保留一个管理员。",
                      false)) {
        std::cout << "已取消。\n";
        ::pause();
        return;
    }

    append_audit("delete_admin", "删除管理员账号：" + id);
    if (sys_.remove_admin(id))
        std::cout << "  √ 已删除管理员账号 " << id << "。\n";
    else
        std::cout << "  ! 删除失败：系统至少要保留一个管理员。\n";
    ::pause();
}

// ============================================================
//  账号安全（自定义需求 2 中 C 能做的部分）
// ============================================================
void AdminMenu::menu_security() {
    while (true) {
        hr();
        std::cout << "【账号安全】\n";
        hr();
        std::cout << "  1. 解锁账号（学生连续 3 次密码错误会锁定；教师/管理员不锁定）\n"
                     "  2. 重置指定账号密码\n"
                     "  3. 批量重置账号密码（按角色）\n"
                     "  0. 返回\n";
        int choice = 0;
        if (!::ask_int("请选择: ", choice)) return;
        switch (choice) {
            case 1: unlock_account_flow(); break;
            case 2: reset_one_password_flow(); break;
            case 3: batch_reset_passwords_flow(); break;
            case 0: return;
            default: std::cout << "  ! 没有这个选项。\n"; break;
        }
    }
}

void AdminMenu::unlock_account_flow() {
    Role role{};
    if (!choose_role(role)) return;
    std::string id;
    if (!ask_text("要解锁的账号（直接回车取消）: ", id, false)) return;
    User* user = find_account(role, id);
    if (user == nullptr) {
        std::cout << "  ! 账号不存在：" << id << "\n";
        ::pause();
        return;
    }

    bool lock_supported = false;
    if (core_compat::query_is_locked(sys_, role, id, lock_supported) &&
        lock_supported) {
        std::cout << "当前状态：已锁定\n";
    } else if (lock_supported) {
        std::cout << "当前状态：未锁定\n";
    }

    bool supported = false;
    const bool ok = core_compat::call_unlock_account(sys_, role, id, supported);
    if (!supported) {
        print_missing_interface(
            "解锁账号",
            "bool unlock_account(Role r, const std::string& id);");
        ::pause();
        return;
    }
    if (ok) {
        append_audit("unlock_account",
                     "解锁" + role_label(role) + "账号：" + id);
        if (!sys_.save())
            std::cout << "  ! 解锁成功，但日志写入失败（请检查 data/ 目录）。\n";
        std::cout << "  √ 已解锁" << role_label(role) << "账号 " << id
                  << "。\n";
    } else {
        std::cout << "  ! 解锁失败。\n";
    }
    ::pause();
}

void AdminMenu::reset_one_password_flow() {
    Role role{};
    if (!choose_role(role)) return;

    std::string id;
    if (role == Role::Student) {
        Student* s = pick_student();
        if (s == nullptr) return;
        id = s->acc.id;
    } else if (role == Role::Teacher) {
        Teacher* t = pick_teacher();
        if (t == nullptr) return;
        id = t->acc.id;
    } else {
        Admin* a = pick_admin();
        if (a == nullptr) return;
        id = a->acc.id;
    }

    reset_account_password(role, id, role_label(role) + " " + id);
    ::pause();
}

void AdminMenu::batch_reset_passwords_flow() {
    const int scope = ::choose_from(
        "选择要重置密码的范围：",
        {"全部学生", "全部教师", "全部管理员", "所有用户（学生+教师+管理员）"});
    if (scope == 0) return;

    std::vector<std::pair<Role, std::string>> targets;
    auto add_role = [&](Role role) -> bool {
        if (role == Role::Student) {
            for (const auto& p : sys_.all_students())
                if (p) targets.emplace_back(role, p->acc.id);
            return true;
        }
        if (role == Role::Teacher) {
            for (const auto& p : sys_.all_teachers())
                if (p) targets.emplace_back(role, p->acc.id);
            return true;
        }
        std::vector<Admin*> admins;
        if (!load_admin_list(admins, true)) return false;
        for (const Admin* a : admins)
            targets.emplace_back(role, a->acc.id);
        return true;
    };

    switch (scope) {
        case 1: add_role(Role::Student); break;
        case 2: add_role(Role::Teacher); break;
        case 3:
            if (!add_role(Role::Admin)) {
                ::pause();
                return;
            }
            break;
        case 4:
            add_role(Role::Student);
            add_role(Role::Teacher);
            if (!add_role(Role::Admin)) {
                std::cout << "  ! 因缺少 all_admins()，为避免只重置部分账号，"
                             "本次未执行；请先用「全部学生」「全部教师」分别重置，"
                             "并请 A 补接口。\n";
                ::pause();
                return;
            }
            break;
        default: return;
    }

    if (targets.empty()) {
        std::cout << "所选范围内没有账号。\n";
        ::pause();
        return;
    }

    std::string new_password;
    if (!ask_new_password(new_password)) return;
    if (!::ask_yes_no("确定把所选 " + std::to_string(targets.size()) +
                          " 个账号的密码全部重置为同一个新密码？",
                      false)) {
        std::cout << "已取消。\n";
        ::pause();
        return;
    }

    append_audit("batch_reset_passwords",
                 "批量重置 " + std::to_string(targets.size()) + " 个账号的密码");
    std::size_t ok_count = 0;
    for (const auto& item : targets)
        if (sys_.reset_password(item.first, item.second, new_password))
            ++ok_count;
    std::cout << "  √ 已重置 " << ok_count << " 个账号的密码。\n";
    ::pause();
}

} // namespace extra

// ============================================================
//  menus.h 约定的唯一入口
// ============================================================
void run_admin_menu(GradeSystem& sys, Admin& adm) {
    // 吃掉 main 里 std::cin >> 留下的换行（与 B 的菜单保持一致）
    std::string leftover;
    std::getline(std::cin, leftover);

    extra::AdminMenu menu(sys, adm.acc.id);
    menu.show();
}
