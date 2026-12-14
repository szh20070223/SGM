#ifndef RANKING_H
#define RANKING_H
// ============================================================
//  ranking.h —— 排名模块（B 负责）
//
//  规则（全组约定）：
//    - 分数区间 0~100（由 GradeSystem::set_score 保证）
//    - 排名按【某一次考试】计算，不跨考试累计
//    - 并列采用 1,1,3 规则：同分同名次，后面跳号
//    - 默认降序（分高者前），descend=false 可升序
// ============================================================

#include <string>
#include <vector>

#include "model.h"

// 一条排名结果
struct RankEntry {
    const Student* stu   = nullptr;
    double         score = 0.0;
    int            rank  = 0;      // 1,1,3 规则下的名次
    bool           tied  = false;  // 是否与上一名并列
};

// ---------- 数据读取小工具 ----------

// 找某次考试记录；没有返回 nullptr
const exam_record* find_exam(const Student& s, const std::string& exam_name);

// 该生是否参加过这次考试
bool has_exam(const Student& s, const std::string& exam_name);

// 该生这次考试是否有这门课
bool has_subject(const Student& s, const std::string& exam_name,
                 const std::string& subject);

// 单科分数；found 报告是否存在该科
double subject_score(const Student& s, const std::string& exam_name,
                     const std::string& subject, bool* found = nullptr);

// 某次考试的总分（各科求和）；没参加返回 0
double total_score(const Student& s, const std::string& exam_name);

// 某次考试的平均分（总分 / 科目数）；没参加返回 0
double average_score(const Student& s, const std::string& exam_name);

// 收集这批学生出现过的所有考试名（去重，按首次出现顺序）
std::vector<std::string> collect_exam_names(const std::vector<Student*>& students);

// ---------- 排名 ----------
class RankManager {
public:
    // 总分排名：只统计参加过该次考试的学生
    std::vector<RankEntry> rank_total(const std::vector<Student*>& students,
                                      const std::string& exam_name,
                                      bool descend = true) const;

    // 单科排名：只统计该次考试里考了这门课的学生
    std::vector<RankEntry> rank_subject(const std::vector<Student*>& students,
                                        const std::string& exam_name,
                                        const std::string& subject,
                                        bool descend = true) const;

    // 平均分排名：平均分 = 总分 / 该次考试科目数
    std::vector<RankEntry> rank_average(const std::vector<Student*>& students,
                                        const std::string& exam_name,
                                        bool descend = true) const;

private:
    // 排序 + 赋名次（1,1,3）
    static std::vector<RankEntry> assign_ranks(std::vector<RankEntry> entries,
                                               bool descend);
};

#endif // RANKING_H
