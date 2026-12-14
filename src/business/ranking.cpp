#include "ranking.h"

#include <algorithm>
#include <cmath>

namespace {

// 分数是 double，比较名次要容忍极小的浮点误差
constexpr double kEps = 1e-9;

bool nearly_equal(double a, double b) { return std::fabs(a - b) < kEps; }

} // namespace

const exam_record* find_exam(const Student& s, const std::string& exam_name) {
    for (const auto& e : s.grades)
        if (e.exam_name == exam_name) return &e;
    return nullptr;
}

bool has_exam(const Student& s, const std::string& exam_name) {
    return find_exam(s, exam_name) != nullptr;
}

bool has_subject(const Student& s, const std::string& exam_name,
                 const std::string& subject) {
    bool found = false;
    subject_score(s, exam_name, subject, &found);
    return found;
}

double subject_score(const Student& s, const std::string& exam_name,
                     const std::string& subject, bool* found) {
    if (found) *found = false;
    const exam_record* e = find_exam(s, exam_name);
    if (e == nullptr) return 0.0;
    for (const auto& g : e->grades) {
        if (g.subject == subject) {
            if (found) *found = true;
            return g.score;
        }
    }
    return 0.0;
}

double total_score(const Student& s, const std::string& exam_name) {
    const exam_record* e = find_exam(s, exam_name);
    if (e == nullptr) return 0.0;
    double sum = 0.0;
    for (const auto& g : e->grades) sum += g.score;
    return sum;
}

double average_score(const Student& s, const std::string& exam_name) {
    const exam_record* e = find_exam(s, exam_name);
    if (e == nullptr || e->grades.empty()) return 0.0;
    return total_score(s, exam_name) / static_cast<double>(e->grades.size());
}

std::vector<std::string> collect_exam_names(const std::vector<Student*>& students) {
    std::vector<std::string> out;
    for (const Student* s : students) {
        if (s == nullptr) continue;
        for (const auto& e : s->grades) {
            if (e.exam_name.empty()) continue;
            if (std::find(out.begin(), out.end(), e.exam_name) == out.end())
                out.push_back(e.exam_name);
        }
    }
    return out;
}

std::vector<RankEntry> RankManager::assign_ranks(std::vector<RankEntry> entries,
                                                 bool descend) {
    std::stable_sort(entries.begin(), entries.end(),
                     [descend](const RankEntry& a, const RankEntry& b) {
                         return descend ? a.score > b.score : a.score < b.score;
                     });

    for (std::size_t i = 0; i < entries.size(); ++i) {
        if (i > 0 && nearly_equal(entries[i].score, entries[i - 1].score)) {
            // 与上一名同分：沿用名次，并标记并列（1,1,3）
            entries[i].rank = entries[i - 1].rank;
            entries[i].tied = true;
        } else {
            // 不同分：名次 = 位置 + 1（并列后自动跳号）
            entries[i].rank = static_cast<int>(i) + 1;
            entries[i].tied = false;
        }
    }
    return entries;
}

std::vector<RankEntry> RankManager::rank_total(const std::vector<Student*>& students,
                                               const std::string& exam_name,
                                               bool descend) const {
    std::vector<RankEntry> list;
    list.reserve(students.size());
    for (const Student* s : students) {
        if (s == nullptr || !has_exam(*s, exam_name)) continue;
        list.push_back({s, total_score(*s, exam_name), 0, false});
    }
    return assign_ranks(std::move(list), descend);
}

std::vector<RankEntry> RankManager::rank_subject(const std::vector<Student*>& students,
                                                 const std::string& exam_name,
                                                 const std::string& subject,
                                                 bool descend) const {
    std::vector<RankEntry> list;
    list.reserve(students.size());
    for (const Student* s : students) {
        if (s == nullptr) continue;
        bool found = false;
        const double score = subject_score(*s, exam_name, subject, &found);
        if (!found) continue;
        list.push_back({s, score, 0, false});
    }
    return assign_ranks(std::move(list), descend);
}

std::vector<RankEntry> RankManager::rank_average(const std::vector<Student*>& students,
                                                 const std::string& exam_name,
                                                 bool descend) const {
    std::vector<RankEntry> list;
    list.reserve(students.size());
    for (const Student* s : students) {
        if (s == nullptr || !has_exam(*s, exam_name)) continue;
        list.push_back({s, average_score(*s, exam_name), 0, false});
    }
    return assign_ranks(std::move(list), descend);
}
