// ============================================================
//  admin_data_menu.cpp —— 管理员端的班级 / 科目 / 成绩管理（C 负责）
// ============================================================
#include "admin_menu.h"

#include <algorithm>
#include <array>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

#include "biz_common.h"
#include "ranking.h"
#include "stats.h"
#include "ui.h"

namespace extra {

// ============================================================
//  班级管理
// ============================================================
void AdminMenu::menu_classes() {
    while (true) {
        hr();
        std::cout << "【班级管理】\n";
        hr();
        std::cout << "  1. 班级列表\n"
                     "  2. 新建班级\n"
                     "  3. 修改班级（名称 / 年级）\n"
                     "  4. 删除班级\n"
                     "  5. 指定 / 取消班主任\n"
                     "  0. 返回\n";
        int choice = 0;
        if (!::ask_int("请选择: ", choice)) return;
        switch (choice) {
            case 1: list_classes(); break;
            case 2: create_class(); break;
            case 3: edit_class(); break;
            case 4: delete_class(); break;
            case 5: assign_head_teacher(); break;
            case 0: return;
            default: std::cout << "  ! 没有这个选项。\n"; break;
        }
    }
}

void AdminMenu::list_classes() {
    if (sys_.classes().empty()) {
        std::cout << "\n还没有班级，请先新建班级。\n";
        ::pause();
        return;
    }

    struct Row {
        std::string id, name, grade, head, count;
    };
    std::vector<Row> rows;
    for (const class_info& c : sys_.classes()) {
        Row row;
        row.id = c.class_id;
        row.name = c.class_name.empty() ? "-" : c.class_name;
        row.grade = c.grade.empty() ? "-" : c.grade;
        if (c.head_teacher_id.empty()) {
            row.head = "-";
        } else {
            const Teacher* teacher = sys_.find_teacher(c.head_teacher_id);
            row.head = teacher == nullptr
                           ? c.head_teacher_id
                           : teacher->acc.name + " (" + teacher->acc.id + ")";
        }
        row.count = std::to_string(sys_.students_of_class(c.class_id).size()) +
                    " 人";
        rows.push_back(std::move(row));
    }

    const std::array<std::string, 5> header = {
        "班级编号", "班级名称", "年级", "班主任", "学生数"};
    std::array<std::size_t, 5> widths{};
    for (std::size_t i = 0; i < header.size(); ++i)
        widths[i] = disp_width(header[i]);
    for (const Row& row : rows) {
        widths[0] = std::max(widths[0], disp_width(row.id));
        widths[1] = std::max(widths[1], disp_width(row.name));
        widths[2] = std::max(widths[2], disp_width(row.grade));
        widths[3] = std::max(widths[3], disp_width(row.head));
        widths[4] = std::max(widths[4], disp_width(row.count));
    }

    auto print_row = [&](const std::array<std::string, 5>& cells) {
        for (std::size_t i = 0; i < cells.size(); ++i) {
            if (i > 0) std::cout << "  ";
            std::cout << pad_right(cells[i], widths[i]);
        }
        std::cout << '\n';
    };

    std::cout << "\n==================== 班级列表 ====================\n";
    print_row(header);
    std::size_t line_width = 0;
    for (std::size_t i = 0; i < widths.size(); ++i)
        line_width += widths[i] + (i > 0 ? 2 : 0);
    std::cout << std::string(line_width, '-') << '\n';
    for (const Row& row : rows)
        print_row({row.id, row.name, row.grade, row.head, row.count});
    std::cout << "共 " << rows.size() << " 个班级\n";
    std::cout << "==================================================\n";
    ::pause();
}

void AdminMenu::create_class() {
    std::string class_id;
    if (!ask_text("班级编号（如 C2401；直接回车取消）: ", class_id, false))
        return;
    if (sys_.find_class(class_id) != nullptr) {
        std::cout << "  ! 班级编号已存在：" << class_id << "\n";
        ::pause();
        return;
    }

    std::string class_name, grade;
    if (!ask_text("班级名称（可空，空则显示编号）: ", class_name, true)) return;
    if (!ask_text("年级（可空）: ", grade, true)) return;
    if (class_name.size() > 60 || grade.size() > 60) {
        std::cout << "  ! 班级名称/年级过长（最多 60 字节）。\n";
        ::pause();
        return;
    }

    class_info info;
    info.class_id = class_id;
    info.class_name = class_name;
    info.grade = grade;

    append_audit("create_class", "新建班级 " + class_id +
                                     (class_name.empty() ? "" : "（" + class_name + "）"));
    if (sys_.add_class(info))
        std::cout << "  √ 已创建班级 " << class_id << "。\n";
    else
        std::cout << "  ! 创建失败（编号重复或数据无法写入）。\n";
    ::pause();
}

void AdminMenu::edit_class() {
    const ClassChoice choice = choose_class(false, false);
    if (choice.cancelled) return;
    const class_info* found = sys_.find_class(choice.class_id);
    if (found == nullptr) {
        std::cout << "  ! 班级不存在。\n";
        ::pause();
        return;
    }
    class_info updated = *found;

    std::string class_name, grade;
    if (!ask_text_keep("班级名称", found->class_name, true, class_name)) return;
    if (!ask_text_keep("年级", found->grade, true, grade)) return;
    if (class_name.size() > 60 || grade.size() > 60) {
        std::cout << "  ! 班级名称/年级过长（最多 60 字节）。\n";
        ::pause();
        return;
    }
    if (class_name == found->class_name && grade == found->grade) {
        std::cout << "没有修改。\n";
        ::pause();
        return;
    }

    updated.class_name = class_name;
    updated.grade = grade;
    if (!::ask_yes_no("确认保存班级修改？", true)) {
        std::cout << "已取消。\n";
        ::pause();
        return;
    }

    append_audit("edit_class", "修改班级信息：" + choice.class_id);
    if (sys_.update_class(updated))
        std::cout << "  √ 班级信息已保存。\n";
    else
        std::cout << "  ! 保存失败。\n";
    ::pause();
}

void AdminMenu::delete_class() {
    const ClassChoice choice = choose_class(false, false);
    if (choice.cancelled) return;
    const class_info* found = sys_.find_class(choice.class_id);
    if (found == nullptr) {
        std::cout << "  ! 班级不存在。\n";
        ::pause();
        return;
    }

    const std::size_t head_count =
        sys_.students_of_class(choice.class_id).size();
    if (head_count > 0) {
        std::cout << "  ! 班级 " << class_label(sys_, choice.class_id)
                  << " 里还有 " << head_count
                  << " 名学生，不能删除；请先给学生转班/取消分班或删除学生。\n";
        ::pause();
        return;
    }

    const std::string label = class_label(sys_, choice.class_id);
    if (!::ask_yes_no("确定删除班级 " + label + " (" + choice.class_id +
                          ")？教师任教班级中的引用会被自动清理。",
                      false)) {
        std::cout << "已取消。\n";
        ::pause();
        return;
    }

    append_audit("delete_class", "删除班级：" + choice.class_id);
    if (sys_.remove_class(choice.class_id))
        std::cout << "  √ 已删除班级 " << label << "。\n";
    else
        std::cout << "  ! 删除失败（班级仍有学生或数据无法写入）。\n";
    ::pause();
}

void AdminMenu::assign_head_teacher() {
    const ClassChoice choice = choose_class(false, false);
    if (choice.cancelled) return;
    const class_info* found = sys_.find_class(choice.class_id);
    if (found == nullptr) {
        std::cout << "  ! 班级不存在。\n";
        ::pause();
        return;
    }

    std::vector<std::string> labels;
    std::vector<std::string> teacher_ids;
    std::vector<Teacher*> teachers;
    for (const auto& p : sys_.all_teachers())
        if (p) teachers.push_back(p.get());
    std::sort(teachers.begin(), teachers.end(),
              [](const Teacher* a, const Teacher* b) {
                  return a->acc.id < b->acc.id;
              });
    for (const Teacher* t : teachers) {
        labels.push_back(t->acc.id + "  " + t->acc.name);
        teacher_ids.push_back(t->acc.id);
    }
    labels.push_back("取消班主任");
    teacher_ids.push_back("");

    std::cout << "\n班级 " << class_label(sys_, choice.class_id)
              << " 当前班主任："
              << (found->head_teacher_id.empty() ? "（无）" : found->head_teacher_id)
              << "\n";
    const int k = ::choose_from("选择新的班主任：", labels);
    if (k == 0) return;
    const std::string teacher_id = teacher_ids[static_cast<std::size_t>(k) - 1];

    if (teacher_id == found->head_teacher_id) {
        std::cout << "班主任没有变化。\n";
        ::pause();
        return;
    }

    append_audit("assign_head_teacher",
                 "班级 " + choice.class_id + " 班主任 -> " +
                     (teacher_id.empty() ? std::string("（取消）") : teacher_id));
    if (sys_.assign_head_teacher(choice.class_id, teacher_id)) {
        if (teacher_id.empty())
            std::cout << "  √ 已取消该班班主任。\n";
        else
            std::cout << "  √ 已指定班主任 " << teacher_id << "。\n";
    } else {
        std::cout << "  ! 操作失败（教师不存在或班级不存在）。\n";
    }
    ::pause();
}

// ============================================================
//  科目管理
// ============================================================
void AdminMenu::menu_subjects() {
    while (true) {
        hr();
        std::cout << "【科目管理】\n";
        hr();
        std::cout << "  1. 科目列表\n"
                     "  2. 新建科目\n"
                     "  3. 删除科目（有成绩引用时需确认强删）\n"
                     "  4. 科目改名\n"
                     "  0. 返回\n";
        int choice = 0;
        if (!::ask_int("请选择: ", choice)) return;
        switch (choice) {
            case 1: list_subjects(); break;
            case 2: create_subject(); break;
            case 3: delete_subject(); break;
            case 4: rename_subject(); break;
            case 0: return;
            default: std::cout << "  ! 没有这个选项。\n"; break;
        }
    }
}

void AdminMenu::list_subjects() {
    if (sys_.subjects().empty()) {
        std::cout << "\n还没有科目，请先新建科目（或通过导入成绩时使用科目）。\n";
        ::pause();
        return;
    }

    std::cout << "\n==================== 科目列表 ====================\n";
    std::cout << pad_right("科目", 20) << "成绩引用条数\n";
    for (const std::string& subject : sys_.subjects()) {
        std::cout << pad_right(subject, 20)
                  << sys_.count_scores_of_subject(subject) << "\n";
    }
    std::cout << "共 " << sys_.subjects().size() << " 个科目\n";
    ::pause();
}

void AdminMenu::create_subject() {
    std::string subject;
    if (!ask_text("新科目名称（直接回车取消）: ", subject, false)) return;
    if (!field_fits(subject)) {
        std::cout << "  ! 科目名称过长（最多 60 字节）。\n";
        ::pause();
        return;
    }
    if (sys_.has_subject(subject)) {
        std::cout << "  ! 科目已存在：" << subject << "\n";
        ::pause();
        return;
    }

    append_audit("create_subject", "新建科目：" + subject);
    if (sys_.add_subject(subject))
        std::cout << "  √ 已创建科目 " << subject << "。\n";
    else
        std::cout << "  ! 创建失败（科目重复或数据无法写入）。\n";
    ::pause();
}

void AdminMenu::delete_subject() {
    const std::vector<std::string>& subjects = sys_.subjects();
    if (subjects.empty()) {
        std::cout << "\n还没有科目。\n";
        ::pause();
        return;
    }
    const int k = ::choose_from("选择要删除的科目：", subjects);
    if (k == 0) return;
    const std::string subject = subjects[static_cast<std::size_t>(k) - 1];
    const std::size_t count = sys_.count_scores_of_subject(subject);

    if (count > 0) {
        std::cout << "  ! 科目 " << subject << " 还有 " << count
                  << " 条成绩引用。\n"
                  << "    强删后这些历史成绩仍保留原科目名，但系统科目列表中将不再有它。\n";
    }
    if (!::ask_yes_no("确定删除科目 " + subject + "？", false)) {
        std::cout << "已取消。\n";
        ::pause();
        return;
    }

    append_audit("delete_subject", "删除科目：" + subject +
                                       (count > 0 ? "（强制，历史成绩保留原科目名）" : ""));
    if (sys_.remove_subject(subject, count > 0))
        std::cout << "  √ 已删除科目 " << subject << "。\n";
    else
        std::cout << "  ! 删除失败：仍有成绩引用（core 拒绝）或科目不存在。\n";
    ::pause();
}

void AdminMenu::rename_subject() {
    const std::vector<std::string>& subjects = sys_.subjects();
    if (subjects.empty()) {
        std::cout << "\n还没有科目。\n";
        ::pause();
        return;
    }
    const int k = ::choose_from("选择要改名的科目：", subjects);
    if (k == 0) return;
    const std::string from = subjects[static_cast<std::size_t>(k) - 1];

    std::string to;
    if (!ask_text("新的科目名称（直接回车取消）: ", to, false)) return;
    if (to == from) {
        std::cout << "科目名称没有变化。\n";
        ::pause();
        return;
    }
    if (!field_fits(to)) {
        std::cout << "  ! 科目名称过长（最多 60 字节）。\n";
        ::pause();
        return;
    }
    if (sys_.has_subject(to)) {
        std::cout << "  ! 目标科目已存在：" << to << "\n";
        ::pause();
        return;
    }

    append_audit("rename_subject", "科目改名：" + from + " -> " + to);
    if (sys_.rename_subject(from, to))
        std::cout << "  √ 已改名为 " << to << "，历史成绩里的科目名也会同步修改。\n";
    else
        std::cout << "  ! 改名失败（科目不存在或目标名称重复）。\n";
    ::pause();
}

// ============================================================
//  成绩管理
// ============================================================
void AdminMenu::menu_scores() {
    while (true) {
        hr();
        std::cout << "【成绩管理】\n";
        hr();
        std::cout << "  1. 按学生查询成绩\n"
                     "  2. 按班级查询成绩单\n"
                     "  3. 录入 / 修正成绩\n"
                     "  0. 返回\n";
        int choice = 0;
        if (!::ask_int("请选择: ", choice)) return;
        switch (choice) {
            case 1: query_student_scores(); break;
            case 2: query_class_scores(); break;
            case 3: record_score(); break;
            case 0: return;
            default: std::cout << "  ! 没有这个选项。\n"; break;
        }
    }
}

void AdminMenu::query_student_scores() {
    Student* student = pick_student();
    if (student == nullptr) return;

    hr();
    std::cout << "学号：" << student->acc.id << "    姓名：" << student->acc.name
              << "    班级："
              << (student->class_id.empty() ? "未分班"
                                            : class_label(sys_, student->class_id))
              << "\n";
    hr();

    if (student->grades.empty()) {
        std::cout << "该学生还没有任何成绩记录。\n";
        ::pause();
        return;
    }

    constexpr std::size_t kSubjectWidth = 12;
    constexpr std::size_t kNumberWidth = 8;
    for (const exam_record& exam : student->grades) {
        std::cout << "\n【" << exam.exam_name << "】"
                  << (exam.date.empty() ? "" : "  日期: " + exam.date) << "\n";
        if (exam.grades.empty()) {
            std::cout << "  （这次考试没有登记科目成绩）\n";
            continue;
        }
        std::cout << pad_right("科目", kSubjectWidth)
                  << pad_left("分数", kNumberWidth)
                  << pad_left("绩点", kNumberWidth) << "\n";
        for (const grade_ele& g : exam.grades) {
            std::cout << pad_right(g.subject, kSubjectWidth)
                      << pad_left(fmt1(g.score), kNumberWidth)
                      << pad_left(fmt1(grade_point(g.score)), kNumberWidth)
                      << "\n";
        }
        std::cout << pad_right("总分", kSubjectWidth)
                  << pad_left(fmt1(total_score(*student, exam.exam_name)),
                              kNumberWidth)
                  << "\n";
        std::cout << pad_right("平均分", kSubjectWidth)
                  << pad_left(fmt1(average_score(*student, exam.exam_name)),
                              kNumberWidth)
                  << "\n";
        std::cout << pad_right("本场绩点", kSubjectWidth)
                  << pad_left(fmt1(gpa_for_exam(*student, exam.exam_name)),
                              kNumberWidth)
                  << "\n";
    }
    std::cout << "\n总平均绩点（4.0制）：" << fmt1(gpa_overall(*student)) << "\n";
    ::pause();
}

void AdminMenu::query_class_scores() {
    const ClassChoice choice = choose_class(true, false);
    if (choice.cancelled) return;

    const std::vector<Student*> students = students_in_class(sys_, choice.class_id);
    if (students.empty()) {
        std::cout << "该范围内还没有学生。\n";
        ::pause();
        return;
    }
    const std::string exam = choose_exam(students, false);
    if (exam.empty()) return;

    std::cout << "\n"
              << exporter_.score_sheet_report(sys_, choice.class_id, exam);
    ::pause();
}

void AdminMenu::record_score() {
    Student* student = pick_student();
    if (student == nullptr) return;

    std::vector<Student*> everyone;
    for (const auto& p : sys_.all_students())
        if (p) everyone.push_back(p.get());
    const std::string exam = choose_exam(everyone, true);
    if (exam.empty()) return;
    const std::string subject = choose_subject(everyone, exam);
    if (subject.empty()) return;

    if (has_subject(*student, exam, subject))
        std::cout << "当前分数：" << fmt1(subject_score(*student, exam, subject))
                  << "\n";
    double score = 0.0;
    while (true) {
        if (!::ask_double("分数（0~100）: ", score)) return;
        if (score >= 0.0 && score <= 100.0) break;
        std::cout << "  ! 分数必须在 0~100 之间。\n";
    }

    const std::string student_id = student->acc.id;
    append_audit("set_score",
                 "录入/修正成绩：" + student_id + " / " + exam + " / " +
                     subject + " = " + fmt1(score));
    if (sys_.set_score(student_id, exam, subject, score))
        std::cout << "  √ 已保存：" << student_id << " | " << exam << " | "
                  << subject << " = " << fmt1(score) << "\n";
    else
        std::cout << "  ! 保存失败（分数非法或学生不存在）。\n";
    ::pause();
}

} // namespace extra
