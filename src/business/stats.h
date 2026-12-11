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

#endif // STATS_H
