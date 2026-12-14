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
    st.fail_count = st.count - st.pass_count;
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

double grade_point(double score) {
    if (score >= 90.0) return 4.0;
    if (score >= 80.0) return 3.0;
    if (score >= 70.0) return 2.0;
    if (score >= 60.0) return 1.0;
    return 0.0;
}

double gpa_for_exam(const Student& s, const std::string& exam_name) {
    for (const auto& e : s.grades) {
        if (e.exam_name != exam_name) continue;
        if (e.grades.empty()) return 0.0;
        double sum = 0.0;
        for (const auto& g : e.grades) sum += grade_point(g.score);
        return sum / static_cast<double>(e.grades.size());
    }
    return 0.0;
}

double gpa_overall(const Student& s) {
    double sum = 0.0;
    int n = 0;
    for (const auto& e : s.grades)
        for (const auto& g : e.grades) {
            sum += grade_point(g.score);
            ++n;
        }
    return n == 0 ? 0.0 : sum / static_cast<double>(n);
}
