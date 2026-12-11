// ============================================================
//  teacher_menu.cpp —— 教师端菜单（B 负责）
//
//  功能：看班级学生、录入/修改成绩、看统计、看排名、改密码。
//  写操作一律走 GradeSystem::set_score（内部已做 0~100 校验并落盘）。
// ============================================================
#include <iostream>
#include <string>
#include <vector>

#include "GradeSystem.h"
#include "biz_common.h"
#include "menu.h"
#include "menus.h"
#include "model.h"
#include "ranking.h"
#include "stats.h"
#include "ui.h"

namespace {

class TeacherMenu : public Menu {
public:
    TeacherMenu(GradeSystem& sys, Teacher& tch) : sys_(sys), tch_(tch) {}

    void show() override;
    std::string title() const override { return "教师菜单"; }

private:
    void list_classes();
    void record_score();
    void show_stats();
    void show_ranking();
    void change_password();

    // 选班级；取消返回空串
    std::string pick_class();
    // 选考试；allow_new 时允许新建。取消返回空串
    std::string pick_exam(const std::vector<Student*>& students, bool allow_new);

    GradeSystem& sys_;
    Teacher&     tch_;
};

std::string TeacherMenu::pick_class() {
    const std::vector<std::string> ids = classes_for_teacher(sys_, tch_);
    if (ids.empty()) {
        std::cout << "\n你名下还没有班级（也没有任何学生数据），请联系管理员分配。\n";
        pause();
        return "";
    }
    std::vector<std::string> labels;
    labels.reserve(ids.size());
    for (const auto& id : ids) {
        const std::size_t n = students_in_class(sys_, id).size();
        labels.push_back(class_label(sys_, id) + "（" + std::to_string(n) + " 人）");
    }
    const int k = choose_from("选择班级：", labels);
    if (k == 0) return "";
    return ids[static_cast<std::size_t>(k) - 1];
}

std::string TeacherMenu::pick_exam(const std::vector<Student*>& students, bool allow_new) {
    const std::vector<std::string> exams = collect_exam_names(students);
    if (exams.empty() && !allow_new) {
        std::cout << "这批学生还没有任何考试记录。\n";
        pause();
        return "";
    }

    std::vector<std::string> options = exams;
    if (allow_new) options.push_back("＋ 新建考试");

    const int k = choose_from("选择考试：", options);
    if (k == 0) return "";

    if (allow_new && k == static_cast<int>(options.size())) {
        std::string name;
        if (!ask_line("新考试名称（如 期中 / 期末）: ", name)) return "";
        return name;
    }
    return exams[static_cast<std::size_t>(k) - 1];
}

void TeacherMenu::show() {
    while (true) {
        hr();
        std::cout << "【" << title() << "】 " << tch_.acc.name
                  << "（" << tch_.acc.id << "）\n";
        hr();
        std::cout << "  1. 我的班级与学生\n"
                     "  2. 录入 / 修改成绩\n"
                     "  3. 班级成绩统计\n"
                     "  4. 班级排名\n"
                     "  5. 修改密码\n"
                     "  0. 退出登录\n";
        int choice = 0;
        if (!ask_int("请选择: ", choice)) return;

        switch (choice) {
            case 1: list_classes();    break;
            case 2: record_score();    break;
            case 3: show_stats();      break;
            case 4: show_ranking();    break;
            case 5: change_password(); break;
            case 0: return;
            default: std::cout << "  ! 没有这个选项。\n"; break;
        }
    }
}

void TeacherMenu::list_classes() {
    const std::vector<std::string> ids = classes_for_teacher(sys_, tch_);
    if (ids.empty()) {
        std::cout << "\n你名下还没有班级。\n";
        pause();
        return;
    }

    for (const auto& id : ids) {
        const std::vector<Student*> sts = students_in_class(sys_, id);
        const std::string label = class_label(sys_, id);
        hr();
        std::cout << "【" << label << "】"
                  << (label == id ? "" : id) << "  共 " << sts.size() << " 人\n";
        hr();
        if (sts.empty()) {
            std::cout << "（还没有学生）\n";
            continue;
        }
        std::cout << pad_right("学号", 14) << pad_right("姓名", 12) << "考试次数\n";
        for (const Student* s : sts)
            std::cout << pad_right(s->acc.id, 14)
                      << pad_right(s->acc.name, 12)
                      << s->grades.size() << '\n';
    }
    hr();
    pause();
}

void TeacherMenu::record_score() {
    const std::string class_id = pick_class();
    if (class_id.empty()) return;

    const std::vector<Student*> sts = students_in_class(sys_, class_id);
    if (sts.empty()) {
        std::cout << "该班还没有学生。\n";
        pause();
        return;
    }

    std::vector<std::string> labels;
    labels.reserve(sts.size());
    for (const Student* s : sts) labels.push_back(s->acc.id + "  " + s->acc.name);

    const int k = choose_from("选择学生：", labels);
    if (k == 0) return;
    Student* target = sts[static_cast<std::size_t>(k) - 1];

    const std::string exam = pick_exam(sts, true);
    if (exam.empty()) return;

    // 科目候选：系统公共科目 + 我教的科目 + 这次考试已有的科目
    std::vector<std::string> subjects = merge_subjects(sys_.subjects(), tch_.subjects);
    subjects = merge_subjects(subjects, subjects_in_exam(sts, exam));

    std::vector<std::string> options = subjects;
    options.push_back("＋ 手动输入科目");

    const int sk = choose_from("选择科目：", options);
    if (sk == 0) return;

    std::string subject;
    if (sk == static_cast<int>(options.size())) {
        if (!ask_line("科目名称: ", subject)) return;
    } else {
        subject = subjects[static_cast<std::size_t>(sk) - 1];
    }

    if (has_subject(*target, exam, subject))
        std::cout << "当前分数: " << fmt1(subject_score(*target, exam, subject)) << '\n';

    double score = 0.0;
    while (true) {
        if (!ask_double("分数 (0~100): ", score)) return;
        if (score >= 0.0 && score <= 100.0) break;
        std::cout << "  ! 分数必须在 0~100 之间。\n";
    }

    if (sys_.set_score(target->acc.id, exam, subject, score))
        std::cout << "已保存：" << target->acc.name << " | " << exam << " | "
                  << subject << " = " << fmt1(score) << '\n';
    else
        std::cout << "保存失败（分数非法或学生不存在）。\n";
    pause();
}

void TeacherMenu::show_stats() {
    const std::string class_id = pick_class();
    if (class_id.empty()) return;

    const std::vector<Student*> sts = students_in_class(sys_, class_id);
    if (sts.empty()) {
        std::cout << "该班还没有学生。\n";
        pause();
        return;
    }

    const std::string exam = pick_exam(sts, false);
    if (exam.empty()) return;

    StatsManager sm;
    const StatsReport report = sm.compute(sts, exam);

    hr();
    std::cout << "【" << class_label(sys_, class_id) << " · " << exam
              << " · 成绩统计】参加人数 " << report.student_count << '\n';
    hr();
    if (report.subjects.empty()) {
        std::cout << "这次考试没有可统计的科目。\n";
        pause();
        return;
    }

    std::cout << pad_right("科目", 12) << pad_left("人数", 6)
              << pad_left("平均", 8) << pad_left("最高", 8)
              << pad_left("最低", 8) << pad_left("及格率", 10) << '\n';

    for (const auto& s : report.subjects) {
        std::cout << pad_right(s.subject, 12)
                  << pad_left(std::to_string(s.count), 6)
                  << pad_left(fmt1(s.mean), 8)
                  << pad_left(fmt1(s.max_score), 8)
                  << pad_left(fmt1(s.min_score), 8)
                  << pad_left(fmt1(s.pass_rate * 100.0) + "%", 10) << '\n';
    }

    std::cout << pad_right("总分", 12)
              << pad_left(std::to_string(report.student_count), 6)
              << pad_left(fmt1(report.total_mean), 8)
              << pad_left(fmt1(report.total_max), 8)
              << pad_left(fmt1(report.total_min), 8) << '\n';
    hr();
    std::cout << "（及格线 " << fmt1(StatsManager::pass_line()) << " 分）\n";
    pause();
}

void TeacherMenu::show_ranking() {
    const std::string class_id = pick_class();
    if (class_id.empty()) return;

    const std::vector<Student*> sts = students_in_class(sys_, class_id);
    if (sts.empty()) {
        std::cout << "该班还没有学生。\n";
        pause();
        return;
    }

    const std::string exam = pick_exam(sts, false);
    if (exam.empty()) return;

    RankManager ranker;
    const std::vector<RankEntry> ranks = ranker.rank_total(sts, exam, true);

    hr();
    std::cout << "【" << class_label(sys_, class_id) << " · " << exam
              << " · 总分排名】共 " << ranks.size() << " 人\n";
    hr();
    print_rank_table(ranks, nullptr);
    hr();
    std::cout << "（* 表示与上一名同分，名次按 1,1,3 规则跳号）\n";
    pause();
}

void TeacherMenu::change_password() {
    std::string oldpwd, newpwd, again;
    if (!ask_line("原密码 : ", oldpwd)) return;
    if (!ask_line("新密码 : ", newpwd)) return;
    if (!ask_line("再输一次: ", again)) return;

    if (newpwd != again) {
        std::cout << "两次输入的新密码不一致，未修改。\n";
        pause();
        return;
    }
    if (newpwd.size() < 4) {
        std::cout << "密码至少 4 位，未修改。\n";
        pause();
        return;
    }
    if (sys_.modify_password(Role::Teacher, tch_.acc.id, oldpwd, newpwd))
        std::cout << "密码修改成功。\n";
    else
        std::cout << "原密码不正确，修改失败。\n";
    pause();
}

} // namespace

void run_teacher_menu(GradeSystem& sys, Teacher& tch) {
    std::string leftover;
    std::getline(std::cin, leftover);

    TeacherMenu menu(sys, tch);
    menu.show();
}
