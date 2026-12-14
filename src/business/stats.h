#ifndef STATS_H
#define STATS_H
// ============================================================
//  stats.h —— 统计模块（B 负责）
//
//  按【某一次考试】统计：
//    - 各科平均分 / 最高分 / 最低分 / 及格人数 / 及格率
//    - 总分平均 / 最高 / 最低
//  及格线默认 60（pass_line() 可统一调整）。
// ============================================================

#include <string>
#include <vector>

#include "model.h"

struct SubjectStats {
    std::string subject;
    int    count       = 0;   // 参加人数
    double mean        = 0.0;
    double max_score   = 0.0;
    double min_score   = 0.0;
    int    pass_count  = 0;   // >= 及格线的人数
    int    fail_count  = 0;   // <  及格线的人数
    double pass_rate   = 0.0; // 0.0 ~ 1.0
};

struct StatsReport {
    std::string exam_name;
    int student_count = 0;                     // 有这次考试记录的人数
    std::vector<SubjectStats> subjects;
    double total_mean = 0.0;
    double total_max  = 0.0;
    double total_min  = 0.0;
};

class StatsManager {
public:
    // 及格线（全组统一：60 分）
    static double pass_line() { return 60.0; }

    StatsReport compute(const std::vector<Student*>& students,
                        const std::string& exam_name) const;
};

// ---------- 绩点 ----------
// 规则（4.0 制阶梯式，全组若要用别的算法只改 grade_point 这一处）：
//   90~100 → 4.0    80~89 → 3.0    70~79 → 2.0    60~69 → 1.0    <60 → 0
double grade_point(double score);

// 某次考试的平均绩点（各科绩点的算术平均）；没参加返回 0
double gpa_for_exam(const Student& s, const std::string& exam_name);

// 所有已录考试、所有科目的总平均绩点
double gpa_overall(const Student& s);

#endif // STATS_H
