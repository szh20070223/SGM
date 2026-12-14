#include "export.h"

#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "biz_common.h"
#include "ranking.h"
#include "stats.h"
#include "ui.h"

namespace {

const char* kExportDir = "exports";

std::string now_stamp() {
    const std::time_t t = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char buf[32];
    std::snprintf(buf, sizeof buf, "%04d%02d%02d_%02d%02d%02d",
                  tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
                  tm.tm_hour, tm.tm_min, tm.tm_sec);
    return buf;
}

// 文件名里不能出现 \ / : * ? " < > |，统一换成下划线
std::string safe_name(const std::string& s) {
    std::string out;
    for (char c : s) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (u < 0x20 || c == '\\' || c == '/' || c == ':' || c == '*' ||
            c == '?' || c == '"' || c == '<' || c == '>' || c == '|')
            out.push_back('_');
        else
            out.push_back(c);
    }
    return out.empty() ? std::string("_") : out;
}

// 写文件：UTF-8 带 BOM（Windows 记事本打开中文不乱码）
bool write_text(const std::string& path, const std::string& content) {
    std::ofstream out(path, std::ios::binary);
    if (!out) return false;
    out << "\xEF\xBB\xBF" << content;
    return static_cast<bool>(out);
}

std::string make_unique_path(const std::string& dir, const std::string& base) {
    std::string path = dir + "/" + base + ".txt";
    int n = 1;
    while (std::filesystem::exists(path))
        path = dir + "/" + base + "_" + std::to_string(n++) + ".txt";
    return path;
}

} // namespace

bool export_student_report(const Student& stu,
                           const std::string& exam_filter,
                           const std::string& subject_filter,
                           std::string& out_path) {
    std::ostringstream oss;
    oss << "==================== 学生个人成绩报表 ====================\n";
    oss << "学号: " << stu.acc.id << "    姓名: " << stu.acc.name
        << "    性别: " << (stu.gender.empty() ? "-" : stu.gender) << "\n";
    oss << "年级: " << (stu.grade.empty() ? "-" : stu.grade)
        << "    班级: " << (stu.class_id.empty() ? "-" : stu.class_id)
        << "    电话: " << (stu.phone.empty() ? "-" : stu.phone) << "\n";
    oss << "筛选: " << (exam_filter.empty() ? "全部考试" : exam_filter)
        << " / " << (subject_filter.empty() ? "全部科目" : subject_filter) << "\n";
    oss << "导出时间: " << now_stamp() << "\n\n";

    bool any = false;
    for (const auto& e : stu.grades) {
        if (!exam_filter.empty() && e.exam_name != exam_filter) continue;

        std::ostringstream section;
        bool section_any = false;
        section << "【" << e.exam_name << "】"
                << (e.date.empty() ? "" : "  考试日期: " + e.date) << "\n";
        section << pad_right("科目", 12) << pad_left("分数", 8) << pad_left("绩点", 8) << "\n";
        for (const auto& g : e.grades) {
            if (!subject_filter.empty() && g.subject != subject_filter) continue;
            section << pad_right(g.subject, 12)
                    << pad_left(fmt1(g.score), 8)
                    << pad_left(fmt1(grade_point(g.score)), 8) << "\n";
            section_any = true;
        }
        if (!section_any) continue;

        any = true;
        oss << section.str();
        oss << pad_right("总分", 12) << pad_left(fmt1(total_score(stu, e.exam_name)), 8) << "\n";
        oss << pad_right("平均分", 12) << pad_left(fmt1(average_score(stu, e.exam_name)), 8) << "\n";
        oss << pad_right("本场绩点", 12) << pad_left(fmt1(gpa_for_exam(stu, e.exam_name)), 8) << "\n\n";
    }

    if (!any) return false;

    oss << "总平均绩点(4.0制): " << fmt1(gpa_overall(stu)) << "\n";
    oss << "==========================================================\n";

    std::error_code ec;
    std::filesystem::create_directories(kExportDir, ec);

    const std::string base = stu.acc.id + "_" + safe_name(stu.acc.name) +
                             "_成绩报表_" + now_stamp();
    out_path = make_unique_path(kExportDir, base);
    return write_text(out_path, oss.str());
}

bool export_class_report(const GradeSystem& sys,
                         const std::string& class_id,
                         const std::string& exam_name,
                         std::string& out_path) {
    const std::vector<Student*> sts = students_in_class(sys, class_id);
    if (sts.empty()) return false;

    RankManager ranker;
    StatsManager sm;
    const std::vector<RankEntry> total_ranks = ranker.rank_total(sts, exam_name, true);
    const std::vector<RankEntry> avg_ranks = ranker.rank_average(sts, exam_name, true);
    const StatsReport report = sm.compute(sts, exam_name);

    std::ostringstream oss;
    const std::string label = class_label(sys, class_id);
    oss << "==================== 班级综合成绩报表 ====================\n";
    oss << "班级: " << label
        << (label == class_id ? "" : " (" + class_id + ")")
        << "    考试: " << exam_name
        << "    导出时间: " << now_stamp() << "\n\n";

    // 一、学生信息
    oss << "一、学生名单（共 " << sts.size() << " 人）\n";
    oss << pad_right("学号", 14) << pad_right("姓名", 12) << pad_right("性别", 8)
        << pad_right("年级", 8) << pad_right("电话", 14) << "\n";
    for (const Student* s : sts)
        oss << pad_right(s->acc.id, 14) << pad_right(s->acc.name, 12)
            << pad_right(s->gender.empty() ? "-" : s->gender, 8)
            << pad_right(s->grade.empty() ? "-" : s->grade, 8)
            << pad_right(s->phone.empty() ? "-" : s->phone, 14) << "\n";
    oss << "\n";

    // 二、成绩单
    const std::vector<std::string> subs = subjects_in_exam(sts, exam_name);
    oss << "二、成绩单（" << exam_name << "）\n";
    oss << pad_right("学号", 14) << pad_right("姓名", 12);
    for (const auto& subj : subs) oss << pad_left(subj, 10);
    oss << pad_left("总分", 9) << pad_left("平均", 9) << "\n";
    for (const Student* s : sts) {
        oss << pad_right(s->acc.id, 14) << pad_right(s->acc.name, 12);
        for (const auto& subj : subs) {
            bool found = false;
            const double sc = subject_score(*s, exam_name, subj, &found);
            oss << pad_left(found ? fmt1(sc) : "-", 10);
        }
        oss << pad_left(fmt1(total_score(*s, exam_name)), 9)
            << pad_left(fmt1(average_score(*s, exam_name)), 9) << "\n";
    }
    oss << "\n";

    // 三、排名
    oss << "三、排名（" << exam_name << "）\n";
    oss << ">> 总分排名\n";
    print_rank_table(oss, total_ranks, nullptr, "总分");
    oss << ">> 平均分排名\n";
    print_rank_table(oss, avg_ranks, nullptr, "平均分");
    for (const auto& subj : subs) {
        const std::vector<RankEntry> list = ranker.rank_subject(sts, exam_name, subj, true);
        oss << ">> " << subj << " 单科排名\n";
        print_rank_table(oss, list, nullptr, subj);
    }
    oss << "\n";

    // 四、统计
    oss << "四、成绩统计（" << exam_name << "）\n";
    oss << pad_right("科目", 12) << pad_left("人数", 6) << pad_left("平均", 9)
        << pad_left("最高", 9) << pad_left("最低", 9) << pad_left("及格", 7)
        << pad_left("不及格", 8) << pad_left("及格率", 10) << "\n";
    for (const auto& s : report.subjects)
        oss << pad_right(s.subject, 12) << pad_left(std::to_string(s.count), 6)
            << pad_left(fmt1(s.mean), 9) << pad_left(fmt1(s.max_score), 9)
            << pad_left(fmt1(s.min_score), 9) << pad_left(std::to_string(s.pass_count), 7)
            << pad_left(std::to_string(s.fail_count), 8)
            << pad_left(fmt1(s.pass_rate * 100.0) + "%", 10) << "\n";
    oss << pad_right("总分", 12) << pad_left(std::to_string(report.student_count), 6)
        << pad_left(fmt1(report.total_mean), 9) << pad_left(fmt1(report.total_max), 9)
        << pad_left(fmt1(report.total_min), 9) << "\n";
    oss << "（及格线 " << fmt1(StatsManager::pass_line()) << " 分）\n";
    oss << "==========================================================\n";

    std::error_code ec;
    std::filesystem::create_directories(kExportDir, ec);

    const std::string base = safe_name(class_id) + "_" + safe_name(exam_name) +
                             "_班级报表_" + now_stamp();
    out_path = make_unique_path(kExportDir, base);
    return write_text(out_path, oss.str());
}
