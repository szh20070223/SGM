#include "GradeSystem.h"
#include "utils.h"
#include <algorithm>
#include <cctype>

void GradeSystem::rebuild_index() {
    stu_index_.clear(); teacher_index_.clear(); admin_index_.clear();
    for (size_t i = 0; i < students_.size(); ++i) stu_index_[students_[i]->acc.id] = i;
    for (size_t i = 0; i < teachers_.size(); ++i) teacher_index_[teachers_[i]->acc.id] = i;
    for (size_t i = 0; i < admins_.size();   ++i) admin_index_[admins_[i]->acc.id]   = i;
}

User* GradeSystem::login(Role r, const std::string& id, const std::string& pwd) {
    User* u = nullptr;
    switch (r) {
        case Role::Student: {
            auto it = stu_index_.find(id);
            if (it != stu_index_.end()) u = students_[it->second].get();
            break;
        }
        case Role::Teacher: {
            auto it = teacher_index_.find(id);
            if (it != teacher_index_.end()) u = teachers_[it->second].get();
            break;
        }
        case Role::Admin: {
            auto it = admin_index_.find(id);
            if (it != admin_index_.end()) u = admins_[it->second].get();
            break;
        }
    }
    if (!u || u->acc.disabled || !u->check_password(pwd)) return nullptr;

    u->add_login_record(now_string());
    append_log(id, u->role_name(), "login", "登录成功");
    save();
    return u;
}

bool GradeSystem::modify_password(Role r, const std::string& id,
                                  const std::string& oldpwd, const std::string& newpwd) {
    User* u = nullptr;
    if (r == Role::Student) u = find_student(id);
    else if (r == Role::Teacher) u = find_teacher(id);
    else u = find_admin(id);
    if (!u || !u->check_password(oldpwd)) return false;
    u->set_password(newpwd);
    append_log(id, u->role_name(), "modify_password", "修改密码");
    save();
    return true;
}

bool GradeSystem::reset_password(Role r, const std::string& id, const std::string& newpwd) {
    User* u = (r == Role::Student) ? (User*)find_student(id)
            : (r == Role::Teacher) ? (User*)find_teacher(id)
            :                        (User*)find_admin(id);
    if (!u) return false;
    u->set_password(newpwd);
    append_log(id, u->role_name(), "reset_password", "管理员重置密码");
    save();
    return true;
}

bool GradeSystem::set_disabled(Role r, const std::string& id, bool disabled) {
    User* u = (r == Role::Student) ? (User*)find_student(id)
            : (r == Role::Teacher) ? (User*)find_teacher(id)
            :                        (User*)find_admin(id);
    if (!u) return false;
    u->acc.disabled = disabled;
    append_log(id, u->role_name(), "set_disabled", disabled ? "禁用" : "启用");
    save();
    return true;
}

void GradeSystem::append_log(const std::string& user_id, const std::string& role,
                             const std::string& action, const std::string& detail) {
    logs_.push_back({now_string(), user_id, role, action, detail});
}

Student* GradeSystem::find_student(const std::string& id) {
    auto it = stu_index_.find(id);
    return it == stu_index_.end() ? nullptr : students_[it->second].get();
}
Teacher* GradeSystem::find_teacher(const std::string& id) {
    auto it = teacher_index_.find(id);
    return it == teacher_index_.end() ? nullptr : teachers_[it->second].get();
}
Admin* GradeSystem::find_admin(const std::string& id) {
    auto it = admin_index_.find(id);
    return it == admin_index_.end() ? nullptr : admins_[it->second].get();
}

std::vector<Student*> GradeSystem::students_of_class(const std::string& class_id) const {
    std::vector<Student*> out;
    for (auto& p : students_)
        if (p->class_id == class_id) out.push_back(p.get());
    return out;
}

bool GradeSystem::add_student(std::unique_ptr<Student> s) {
    if (!s || s->acc.id.empty() || stu_index_.count(s->acc.id)) return false;
    students_.push_back(std::move(s));
    stu_index_[students_.back()->acc.id] = students_.size() - 1;
    save();
    return true;
}
bool GradeSystem::add_teacher(std::unique_ptr<Teacher> t) {
    if (!t || t->acc.id.empty() || teacher_index_.count(t->acc.id)) return false;
    teachers_.push_back(std::move(t));
    teacher_index_[teachers_.back()->acc.id] = teachers_.size() - 1;
    save();
    return true;
}
bool GradeSystem::add_admin(std::unique_ptr<Admin> a) {
    if (!a || a->acc.id.empty() || admin_index_.count(a->acc.id)) return false;
    admins_.push_back(std::move(a));
    admin_index_[admins_.back()->acc.id] = admins_.size() - 1;
    save();
    return true;
}

bool GradeSystem::remove_student(const std::string& id) {
    auto it = stu_index_.find(id);
    if (it == stu_index_.end()) return false;
    size_t idx = it->second, last = students_.size() - 1;
    if (idx != last) {                                   // 末尾交换法，O(1)
        std::swap(students_[idx], students_[last]);
        stu_index_[students_[idx]->acc.id] = idx;
    }
    students_.pop_back();
    stu_index_.erase(id);
    save();
    return true;
}

bool GradeSystem::set_score(const std::string& stu_id, const std::string& exam_name,
                            const std::string& subject, double score) {
    if (score < 0.0 || score > 100.0) return false;      // 合法区间校验
    Student* s = find_student(stu_id);
    if (!s) return false;

    exam_record* er = nullptr;
    for (auto& e : s->grades)
        if (e.exam_name == exam_name) { er = &e; break; }
    if (!er) {
        s->grades.push_back({exam_name, now_date(), {}});
        er = &s->grades.back();
    }
    for (auto& g : er->grades)
        if (g.subject == subject) { g.score = score; save(); return true; }
    er->grades.push_back({subject, score});
    save();
    return true;
}

// ============================================================
//  班级 / 科目管理（A 提供）
//
//  设计约定：
//   - 班级、科目的权威数据仍是 classes_ / subjects_ 两个 vector，
//     持久化由 persistence.cpp 的 classes.json / subjects.json 负责，这里不碰文件格式；
//   - 不新增索引：班级/科目数量是几十级别，线性查找比维护第二套索引更不容易出错；
//   - 写操作失败一律"不改任何数据"，避免半途状态被 save() 带进文件；
//   - 空串有语义：set_student_class("") = 取消分班，assign_head_teacher("") = 取消班主任。
// ============================================================
namespace {

// 去掉首尾空白：控制台输入容易带空格，直接比较会误判"重复/不存在"
std::string trim_copy(const std::string& text) {
    std::size_t begin = 0;
    std::size_t end = text.size();
    while (begin < end && std::isspace(static_cast<unsigned char>(text[begin]))) ++begin;
    while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1]))) --end;
    return text.substr(begin, end - begin);
}

} // namespace

const class_info* GradeSystem::find_class(const std::string& class_id) const {
    const std::string id = trim_copy(class_id);
    if (id.empty()) return nullptr;
    for (const auto& c : classes_)
        if (c.class_id == id) return &c;
    return nullptr;
}

bool GradeSystem::add_class(const class_info& c) {
    const std::string id = trim_copy(c.class_id);
    if (id.empty() || find_class(id)) return false;
    if (!c.head_teacher_id.empty() && !find_teacher(c.head_teacher_id)) return false;

    classes_.push_back(c);
    classes_.back().class_id = id;          // 存的是去空白后的 id
    save();
    return true;
}

bool GradeSystem::update_class(const class_info& c) {
    const std::string id = trim_copy(c.class_id);
    if (id.empty()) return false;
    if (!c.head_teacher_id.empty() && !find_teacher(c.head_teacher_id)) return false;

    for (auto& x : classes_) {
        if (x.class_id != id) continue;
        x.class_name      = c.class_name;
        x.grade           = c.grade;
        x.head_teacher_id = c.head_teacher_id;
        save();
        return true;
    }
    return false;
}

bool GradeSystem::remove_class(const std::string& class_id) {
    const std::string id = trim_copy(class_id);
    if (id.empty()) return false;

    auto it = std::find_if(classes_.begin(), classes_.end(),
                           [&id](const class_info& c) { return c.class_id == id; });
    if (it == classes_.end()) return false;

    // 班内还有学生就不许删，否则学生的 class_id 会指向不存在的班级
    for (const auto& s : students_)
        if (s && s->class_id == id) return false;

    // 顺带清掉教师侧引用，避免 teach_class_ids 里留下已经不存在的班级
    for (auto& t : teachers_) {
        if (!t) continue;
        auto& ids = t->teach_class_ids;
        ids.erase(std::remove(ids.begin(), ids.end(), id), ids.end());
    }

    classes_.erase(it);
    save();
    return true;
}

bool GradeSystem::assign_head_teacher(const std::string& class_id,
                                     const std::string& teacher_id) {
    const std::string cid = trim_copy(class_id);
    const std::string tid = trim_copy(teacher_id);
    if (cid.empty()) return false;
    if (!tid.empty() && !find_teacher(tid)) return false;

    for (auto& c : classes_) {
        if (c.class_id != cid) continue;
        c.head_teacher_id = tid;            // 空串 = 取消班主任
        save();
        return true;
    }
    return false;
}

bool GradeSystem::set_student_class(const std::string& stu_id,
                                    const std::string& class_id) {
    Student* s = find_student(trim_copy(stu_id));
    if (!s) return false;

    const std::string cid = trim_copy(class_id);
    if (!cid.empty() && !find_class(cid)) return false;   // 不允许分到没登记的班

    s->class_id = cid;                      // 空串 = 取消分班
    save();
    return true;
}

bool GradeSystem::add_teacher_class(const std::string& teacher_id,
                                    const std::string& class_id) {
    Teacher* t = find_teacher(trim_copy(teacher_id));
    const std::string cid = trim_copy(class_id);
    if (!t || cid.empty() || !find_class(cid)) return false;

    if (std::find(t->teach_class_ids.begin(), t->teach_class_ids.end(), cid)
        != t->teach_class_ids.end())
        return true;                        // 已经在了，幂等返回成功

    t->teach_class_ids.push_back(cid);
    save();
    return true;
}

bool GradeSystem::remove_teacher_class(const std::string& teacher_id,
                                       const std::string& class_id) {
    Teacher* t = find_teacher(trim_copy(teacher_id));
    const std::string cid = trim_copy(class_id);
    if (!t || cid.empty()) return false;

    auto& ids = t->teach_class_ids;
    auto it = std::find(ids.begin(), ids.end(), cid);
    if (it == ids.end()) return false;

    ids.erase(it);
    save();
    return true;
}

bool GradeSystem::has_subject(const std::string& subject) const {
    const std::string s = trim_copy(subject);
    if (s.empty()) return false;
    return std::find(subjects_.begin(), subjects_.end(), s) != subjects_.end();
}

bool GradeSystem::add_subject(const std::string& subject) {
    const std::string s = trim_copy(subject);
    if (s.empty() || has_subject(s)) return false;

    subjects_.push_back(s);
    save();
    return true;
}

std::size_t GradeSystem::count_scores_of_subject(const std::string& subject) const {
    const std::string s = trim_copy(subject);
    if (s.empty()) return 0;

    std::size_t count = 0;
    for (const auto& p : students_) {
        if (!p) continue;
        for (const auto& e : p->grades)
            for (const auto& g : e.grades)
                if (g.subject == s) ++count;
    }
    return count;
}

bool GradeSystem::remove_subject(const std::string& subject, bool force) {
    const std::string s = trim_copy(subject);
    if (s.empty()) return false;

    auto it = std::find(subjects_.begin(), subjects_.end(), s);
    if (it == subjects_.end()) return false;
    // 已有成绩引用的科目默认拒绝删除，避免菜单里的科目和学生成绩对不上；
    // 管理员确认后可以用 force=true 强删（成绩记录不动，仍按原科目名保留）。
    if (!force && count_scores_of_subject(s) > 0) return false;

    subjects_.erase(it);
    save();
    return true;
}

bool GradeSystem::rename_subject(const std::string& from, const std::string& to) {
    const std::string a = trim_copy(from);
    const std::string b = trim_copy(to);
    if (a.empty() || b.empty() || a == b) return false;

    auto it = std::find(subjects_.begin(), subjects_.end(), a);
    if (it == subjects_.end() || has_subject(b)) return false;

    *it = b;
    // 科目改名要连历史成绩一起改，否则排名/统计里会出现"新旧两个科目"
    for (auto& p : students_) {
        if (!p) continue;
        for (auto& e : p->grades)
            for (auto& g : e.grades)
                if (g.subject == a) g.subject = b;
    }
    save();
    return true;
}

