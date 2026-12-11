#include "stats.h"

#include <algorithm>

namespace {

// 把一组分数汇总成一条 SubjectStats
SubjectStats summarize(const std::string& subject, const std::vector<double>& scores) {
    SubjectStats st;
    st.subject = subject;
    st.count   = static_cast<int>(scores.size());
    if (scores.empty()) return st;

    double sum  = 0.0;
    st.max_score = scores.front();
    st.min_score = scores.front();
    for (double s : scores) {
        sum += s;
        st.max_score = std::max(st.max_score, s);
        st.min_score = std::min(st.min_score, s);
        if (s >= StatsManager::pass_line()) ++st.pass_count;
    }
    st.mean      = sum / static_cast<double>(scores.size());
    st.pass_rate = static_cast<double>(st.pass_count) / static_cast<double>(scores.size());
    return st;
}

} // namespace

StatsReport StatsManager::compute(const std::vector<Student*>& students,
                                  const std::string& exam_name) const {
    StatsReport report;
    report.exam_name = exam_name;

    // 1) 先收集这门考试的科目集合 + 每科分数
    std::vector<std::string> subjects;
    std::vector<std::vector<double>> bucket;

    std::vector<double> totals;

    for (const Student* s : students) {
        if (s == nullptr) continue;
        const exam_record* e = nullptr;
        for (const auto& rec : s->grades)
            if (rec.exam_name == exam_name) { e = &rec; break; }
        if (e == nullptr) continue;

        ++report.student_count;

        double total = 0.0;
        for (const auto& g : e->grades) {
            auto it = std::find(subjects.begin(), subjects.end(), g.subject);
            std::size_t idx;
            if (it == subjects.end()) {
                idx = subjects.size();
                subjects.push_back(g.subject);
                bucket.emplace_back();
            } else {
                idx = static_cast<std::size_t>(it - subjects.begin());
            }
            bucket[idx].push_back(g.score);
            total += g.score;
        }
        totals.push_back(total);
    }

    // 2) 每科汇总
    for (std::size_t i = 0; i < subjects.size(); ++i)
        report.subjects.push_back(summarize(subjects[i], bucket[i]));

    // 3) 总分汇总
    if (!totals.empty()) {
        double sum = 0.0;
        report.total_max = totals.front();
        report.total_min = totals.front();
        for (double t : totals) {
            sum += t;
            report.total_max = std::max(report.total_max, t);
            report.total_min = std::min(report.total_min, t);
        }
        report.total_mean = sum / static_cast<double>(totals.size());
    }
    return report;
}
