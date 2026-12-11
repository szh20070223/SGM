#include "biz_common.h"

#include <algorithm>
#include <iostream>

#include "ui.h"

namespace {

void push_unique(std::vector<std::string>& v, const std::string& s) {
    if (s.empty()) return;
    if (std::find(v.begin(), v.end(), s) == v.end()) v.push_back(s);
}

} // namespace

std::vector<std::string> class_ids_of(const GradeSystem& sys) {
    std::vector<std::string> out;
    for (const auto& p : sys.all_students())
        if (p) push_unique(out, p->class_id);
    // 也把 classes() 里登记过的算进来（即使还没有学生）
    for (const auto& c : sys.classes()) push_unique(out, c.class_id);
    return out;
}

std::vector<std::string> classes_for_teacher(const GradeSystem& sys, const Teacher& t) {
    if (!t.teach_class_ids.empty()) return t.teach_class_ids;
    return class_ids_of(sys);
}

std::vector<Student*> students_in_class(const GradeSystem& sys, const std::string& class_id) {
    if (class_id.empty()) {
        std::vector<Student*> all;
        for (const auto& p : sys.all_students())
            if (p) all.push_back(p.get());
        return all;
    }
    return sys.students_of_class(class_id);
}

std::string class_label(const GradeSystem& sys, const std::string& class_id) {
    for (const auto& c : sys.classes())
        if (c.class_id == class_id)
            return c.class_name.empty() ? class_id : c.class_name;
    return class_id;
}

std::vector<std::string> subjects_in_exam(const std::vector<Student*>& students,
                                          const std::string& exam_name) {
    std::vector<std::string> out;
    for (const Student* s : students) {
        if (s == nullptr) continue;
        for (const auto& e : s->grades) {
            if (e.exam_name != exam_name) continue;
            for (const auto& g : e.grades) push_unique(out, g.subject);
        }
    }
    return out;
}

std::vector<std::string> merge_subjects(const std::vector<std::string>& sys_subjects,
                                        const std::vector<std::string>& extra) {
    std::vector<std::string> out;
    for (const auto& s : sys_subjects) push_unique(out, s);
    for (const auto& s : extra) push_unique(out, s);
    return out;
}

void print_rank_table(const std::vector<RankEntry>& ranks, const Student* highlight) {
    std::cout << "    " << pad_left("名次", 5) << "  "
              << pad_right("学号", 13)
              << pad_right("姓名", 11)
              << pad_left("总分", 8) << '\n';

    for (const auto& r : ranks) {
        const bool me = (highlight != nullptr && r.stu == highlight);
        std::string rank_text = std::to_string(r.rank);
        if (r.tied) rank_text += "*";          // * 表示与上一名同分

        std::cout << (me ? ">>" : "  ") << "  "
                  << pad_left(rank_text, 5) << "  "
                  << pad_right(r.stu->acc.id, 13)
                  << pad_right(r.stu->acc.name, 11)
                  << pad_left(fmt1(r.score), 8)
                  << (me ? "  ← 我" : "") << '\n';
    }
}
