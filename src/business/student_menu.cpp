// ============================================================
//  student_menu.cpp —— 学生端菜单（B 负责）
//
//  继承 Menu（menu.h）实现多态；入口函数 run_student_menu 由 menus.h 声明。
//  数据访问一律走 GradeSystem 的公有方法，不碰私有成员。
// ============================================================
#include <iostream>
#include <string>
#include <vector>

#include "GradeSystem.h"
#include "biz_common.h"
#include "export.h"
#include "extra/security.h"
#include "menu.h"
#include "menus.h"
#include "model.h"
#include "ranking.h"
#include "stats.h"
#include "ui.h"

namespace {

class StudentMenu : public Menu {
public:
    StudentMenu(GradeSystem& sys, Student& stu) : sys_(sys), stu_(stu) {}

    void show() override;
    std::string title() const override { return "学生菜单"; }

private:
    void show_info();
    void show_login_history();
    void show_scores();
    void show_ranking();
    void export_scores();
    void change_password();

    // 同班同学（自己也在里面）；没有班级信息时退回全校
    std::vector<Student*> classmates();

    GradeSystem& sys_;
    Student&     stu_;
};

std::vector<Student*> StudentMenu::classmates() {
    std::vector<Student*> peers = students_in_class(sys_, stu_.class_id);
    if (peers.empty()) return students_in_class(sys_, "");
    return peers;
}

void StudentMenu::show() {
    while (true) {
        hr();
        std::cout << "【" << title() << "】 " << stu_.acc.name
                  << "（" << stu_.acc.id << "）\n";
        hr();
        std::cout << "  1. 查看个人信息\n"
                     "  2. 查看登录记录\n"
                     "  3. 查看成绩（单科 / 总分 / 平均分 / 绩点）\n"
                     "  4. 查看排名（总分 / 平均分 / 单科）\n"
                     "  5. 导出个人成绩报表\n"
                     "  6. 修改密码\n"
                     "  0. 退出登录\n";
        int choice = 0;
        if (!ask_int("请选择: ", choice)) return;

        switch (choice) {
            case 1: show_info();         break;
            case 2: show_login_history(); break;
            case 3: show_scores();       break;
            case 4: show_ranking();      break;
            case 5: export_scores();     break;
            case 6: change_password();   break;
            case 0: return;
            default: std::cout << "  ! 没有这个选项。\n"; break;
        }
    }
}

void StudentMenu::show_info() {
    hr();
    std::cout << "  学号     : " << stu_.acc.id << '\n'
              << "  姓名     : " << stu_.acc.name << '\n'
              << "  性别     : " << (stu_.gender.empty() ? "（未填）" : stu_.gender) << '\n'
              << "  班级     : " << (stu_.class_id.empty() ? "（未分班）"
                                                          : class_label(sys_, stu_.class_id)) << '\n'
              << "  年级     : " << (stu_.grade.empty() ? "（未填）" : stu_.grade) << '\n'
              << "  联系电话 : " << (stu_.phone.empty() ? "（未填）" : stu_.phone) << '\n'
              << "  状态     : " << (stu_.acc.disabled ? "已禁用" : "正常") << '\n';
    hr();
    pause();
}

void StudentMenu::show_login_history() {
    hr();
    std::cout << "【登录记录】共 " << stu_.acc.login_history.size() << " 条\n";
    hr();
    if (stu_.acc.login_history.empty()) {
        std::cout << "（暂无记录）\n";
    } else {
        // 最新的在最上面
        for (auto it = stu_.acc.login_history.rbegin();
             it != stu_.acc.login_history.rend(); ++it)
            std::cout << "  " << *it << '\n';
    }
    hr();
    pause();
}

void StudentMenu::show_scores() {
    if (stu_.grades.empty()) {
        std::cout << "\n还没有成绩记录。\n";
        pause();
        return;
    }

    constexpr std::size_t kSubjW = 12;
    constexpr std::size_t kScoreW = 8;

    for (const auto& exam : stu_.grades) {
        hr();
        std::cout << "【" << exam.exam_name << "】"
                  << (exam.date.empty() ? "" : "  考试日期: " + exam.date) << '\n';
        hr();
        std::cout << pad_right("科目", kSubjW) << pad_left("分数", kScoreW)
                  << pad_left("绩点", kScoreW) << '\n';

        if (exam.grades.empty()) {
            std::cout << "（这次考试没有登记科目成绩）\n";
            continue;
        }
        for (const auto& g : exam.grades)
            std::cout << pad_right(g.subject, kSubjW)
                      << pad_left(fmt1(g.score), kScoreW)
                      << pad_left(fmt1(grade_point(g.score)), kScoreW) << '\n';
        std::cout << pad_right("总分", kSubjW)
                  << pad_left(fmt1(total_score(stu_, exam.exam_name)), kScoreW) << '\n';
        std::cout << pad_right("平均分", kSubjW)
                  << pad_left(fmt1(average_score(stu_, exam.exam_name)), kScoreW) << '\n';
        std::cout << pad_right("本场绩点", kSubjW)
                  << pad_left(fmt1(gpa_for_exam(stu_, exam.exam_name)), kScoreW) << '\n';
    }
    hr();
    std::cout << "总平均绩点（4.0制）: " << fmt1(gpa_overall(stu_)) << '\n';
    hr();
    pause();
}

void StudentMenu::show_ranking() {
    std::vector<Student*> peers = classmates();
    std::vector<std::string> exams = collect_exam_names(peers);
    if (exams.empty()) {
        std::cout << "\n还没有任何考试数据，无法排名。\n";
        pause();
        return;
    }

    std::string exam = exams.back();          // 默认最近一次录入的考试
    if (exams.size() > 1) {
        const int k = choose_from("选择要查看的考试：", exams);
        if (k == 0) return;
        exam = exams[static_cast<std::size_t>(k) - 1];
    }

    RankManager ranker;

    // 1) 总分排名
    const std::vector<RankEntry> total_ranks = ranker.rank_total(peers, exam, true);
    hr();
    std::cout << "【" << exam << " · 班级总分排名】共 " << peers.size() << " 人\n";
    hr();
    // 学生只看名次，不暴露其他同学的成绩
    print_rank_table(total_ranks, &stu_, "总分", false);

    // 2) 平均分排名
    const std::vector<RankEntry> avg_ranks = ranker.rank_average(peers, exam, true);
    std::cout << "\n【" << exam << " · 班级平均分排名】共 " << peers.size() << " 人\n";
    print_rank_table(avg_ranks, &stu_, "平均分", false);

    // 3) 单科名次：只报自己的位置，避免刷屏
    const std::vector<std::string> subs = subjects_in_exam(peers, exam);
    if (!subs.empty()) {
        std::cout << '\n' << pad_right("科目", 12) << pad_left("名次", 6)
                  << pad_left("人数", 6) << pad_left("分数", 8) << '\n';
        for (const auto& subj : subs) {
            const std::vector<RankEntry> list = ranker.rank_subject(peers, exam, subj, true);
            for (const auto& r : list) {
                if (r.stu != &stu_) continue;
                std::cout << pad_right(subj, 12)
                          << pad_left(std::to_string(r.rank), 6)
                          << pad_left(std::to_string(list.size()), 6)
                          << pad_left(fmt1(r.score), 8) << '\n';
            }
        }
    }
    hr();
    std::cout << "（* 表示与上一名同分，名次按 1,1,3 规则跳号）\n";
    pause();
}

void StudentMenu::export_scores() {
    if (stu_.grades.empty()) {
        std::cout << "\n还没有成绩记录，没有可导出的内容。\n";
        pause();
        return;
    }

    std::string exam_filter;
    std::string subject_filter;

    std::cout << "\n导出范围：\n"
                 "  1. 全部成绩\n"
                 "  2. 指定考试\n"
                 "  3. 指定科目\n"
                 "  0. 返回\n";
    int choice = 0;
    if (!ask_int("请选择: ", choice)) return;
    if (choice == 0) return;

    if (choice == 2) {
        const std::vector<std::string> exams = collect_exam_names({&stu_});
        const int k = choose_from("选择考试：", exams);
        if (k == 0) return;
        exam_filter = exams[static_cast<std::size_t>(k) - 1];
    } else if (choice == 3) {
        std::vector<std::string> subs;
        for (const auto& e : stu_.grades)
            for (const auto& g : e.grades) {
                bool exists = false;
                for (const auto& s : subs) if (s == g.subject) { exists = true; break; }
                if (!exists) subs.push_back(g.subject);
            }
        const int k = choose_from("选择科目：", subs);
        if (k == 0) return;
        subject_filter = subs[static_cast<std::size_t>(k) - 1];
    } else if (choice != 1) {
        std::cout << "  ! 没有这个选项。\n";
        return;
    }

    std::string path;
    if (export_student_report(stu_, exam_filter, subject_filter, path)) {
        std::cout << "\n导出成功: " << path << '\n';
        // 需求要求记录"所有用户的数据导出行为"
        sys_.append_log(stu_.acc.id, "学生", "export_scores",
                        "导出个人成绩报表：" + path);
        sys_.save();
    } else {
        std::cout << "\n导出失败：没有可写的数据，或文件无法创建。\n";
    }
    pause();
}

void StudentMenu::change_password() {
    std::string oldpwd, newpwd, again;
    if (!ask_line("原密码 : ", oldpwd)) return;
    if (!ask_line("新密码 : ", newpwd)) return;
    if (!ask_line("再输一次: ", again)) return;

    if (newpwd != again) {
        std::cout << "两次输入的新密码不一致，未修改。\n";
        pause();
        return;
    }
    const std::string policy = extra::PasswordPolicy::validate(newpwd);
    if (!policy.empty()) {
        std::cout << "新密码不符合要求：" << policy << "，未修改。\n";
        pause();
        return;
    }
    if (sys_.modify_password(Role::Student, stu_.acc.id, oldpwd, newpwd))
        std::cout << "密码修改成功。\n";
    else
        std::cout << "原密码不正确，修改失败。\n";
    pause();
}

} // namespace

void run_student_menu(GradeSystem& sys, Student& stu) {
    // 吃掉登录时 std::cin >> 留在缓冲区的换行，否则第一次选择会被直接跳过
    std::string leftover;
    std::getline(std::cin, leftover);

    StudentMenu menu(sys, stu);
    menu.show();
}
