#include "GradeSystem.h"
#include "utils.h"
#include "extra/security.h"
#include <algorithm>
#include <cctype>
#include <unordered_set>

namespace {

// 把可能的明文密码转成加盐哈希：旧版本数据、以及外部导入的行都走这里
void ensure_hashed(User& u) {
    if (!u.acc.pwd.empty() && !User::is_hashed(u.acc.pwd))
        u.set_password(u.acc.pwd);
}

} // namespace

void GradeSystem::rebuild_index() {
    stu_index_.clear(); teacher_index_.clear(); admin_index_.clear();
    for (size_t i = 0; i < students_.size(); ++i) stu_index_[students_[i]->acc.id] = i;
    for (size_t i = 0; i < teachers_.size(); ++i) teacher_index_[teachers_[i]->acc.id] = i;
    for (size_t i = 0; i < admins_.size();   ++i) admin_index_[admins_[i]->acc.id]   = i;
}

User* GradeSystem::find_user(Role r, const std::string& id) {
    switch (r) {
        case Role::Student: return find_student(id);
        case Role::Teacher: return find_teacher(id);
        case Role::Admin:   return find_admin(id);
    }
    return nullptr;
}

const User* GradeSystem::find_user(Role r, const std::string& id) const {
    switch (r) {
        case Role::Student: {
            auto it = stu_index_.find(id);
            return it == stu_index_.end() ? nullptr : students_[it->second].get();
        }
        case Role::Teacher: {
            auto it = teacher_index_.find(id);
            return it == teacher_index_.end() ? nullptr : teachers_[it->second].get();
        }
        case Role::Admin: {
            auto it = admin_index_.find(id);
            return it == admin_index_.end() ? nullptr : admins_[it->second].get();
        }
    }
    return nullptr;
}

User* GradeSystem::login(Role r, const std::string& id, const std::string& pwd) {
    User* u = find_user(r, id);
    if (!u) return nullptr;

    // 仅学生账号会因连续密码错误被锁定；教师 / 管理员不锁定
    const bool lockable = (r == Role::Student);
    if (lockable && u->acc.locked) return nullptr;   // 已锁定：密码对也不放行
    if (u->acc.disabled) return nullptr;

    if (!u->check_password(pwd)) {
        if (lockable) {
            ++u->acc.failed_login_attempts;
            if (u->acc.failed_login_attempts >= max_login_attempts())
                u->acc.locked = true;
            append_log(id, u->role_name(), "login_failed",
                       u->acc.locked ? "密码错误，账号已锁定" : "密码错误");
            save();
        } else if (u->acc.locked || u->acc.failed_login_attempts != 0) {
            // 教师 / 管理员不锁定：顺手清掉旧数据里可能残留的锁定标记
            u->acc.locked = false;
            u->acc.failed_login_attempts = 0;
            save();
        }
        return nullptr;
    }

    // 登录成功：清零失败次数并解锁（教师 / 管理员本身不会被锁）
    u->acc.failed_login_attempts = 0;
    u->acc.locked = false;

    // 旧版本的明文密码：登录成功后原地升级成加盐哈希，随本次 save() 落盘
    if (!u->acc.pwd.empty() && !User::is_hashed(u->acc.pwd))
        u->set_password(pwd);

    u->add_login_record(now_string());
    append_log(id, u->role_name(), "login", "登录成功");
    save();
    return u;
}

// 登录锁定只作用于学生；教师 / 管理员恒返回未锁定（接口保留给 C 的 core_compat 探测）
bool GradeSystem::is_locked(Role r, const std::string& id) const {
    if (r != Role::Student) return false;
    const User* u = find_user(r, id);
    return u != nullptr && u->acc.locked;
}

int GradeSystem::failed_login_attempts(Role r, const std::string& id) const {
    if (r != Role::Student) return 0;
    const User* u = find_user(r, id);
    return u == nullptr ? 0 : u->acc.failed_login_attempts;
}

bool GradeSystem::unlock_account(Role r, const std::string& id) {
    User* u = find_user(r, id);
    if (!u) return false;
    u->acc.failed_login_attempts = 0;
    u->acc.locked = false;
    save();
    return true;
}

bool GradeSystem::modify_password(Role r, const std::string& id,
                                  const std::string& oldpwd, const std::string& newpwd) {
    // 新密码必须通过统一强度策略（与 C 的账号安全菜单同一套规则）
    if (!extra::PasswordPolicy::validate(newpwd).empty()) return false;
    User* u = find_user(r, id);
    if (!u || !u->check_password(oldpwd)) return false;
    u->set_password(newpwd);
    append_log(id, u->role_name(), "modify_password", "修改密码");
    save();
    return true;
}

bool GradeSystem::reset_password(Role r, const std::string& id, const std::string& newpwd) {
    if (!extra::PasswordPolicy::validate(newpwd).empty()) return false;
    User* u = find_user(r, id);
    if (!u) return false;
    u->set_password(newpwd);
    // 管理员重置密码后顺手解除锁定，避免"密码已重置但账号仍锁着"
    u->acc.failed_login_attempts = 0;
    u->acc.locked = false;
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
    trim_logs();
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

// 审计日志：最近 n 条，最新的在前（管理员端直接按顺序打印即可）
std::vector<log_entry> GradeSystem::recent_logs(std::size_t n) const {
    const std::size_t take = (n == 0 || n > logs_.size()) ? logs_.size() : n;
    std::vector<log_entry> out;
    out.reserve(take);
    for (std::size_t i = 0; i < take; ++i)
        out.push_back(logs_[logs_.size() - 1 - i]);
    return out;
}

// 只保留最近 log_limit() 条：logs.json 不会无限膨胀（append 后与 load 后都调）
void GradeSystem::trim_logs() {
    if (logs_.size() <= log_limit()) return;
    logs_.erase(logs_.begin(),
                logs_.begin() + static_cast<std::ptrdiff_t>(logs_.size() - log_limit()));
}

// 清空全部日志并立即落盘；不自动追加新日志（调用方自己补"谁清空的"审计记录）
bool GradeSystem::clear_logs() {
    std::vector<log_entry> backup = logs_;
    logs_.clear();
    if (!save()) {          // 落盘失败就把内存恢复，避免内存和文件不一致
        logs_ = std::move(backup);
        return false;
    }
    return true;
}

bool GradeSystem::add_student(std::unique_ptr<Student> s) {
    if (!s || s->acc.id.empty() || stu_index_.count(s->acc.id)) return false;
    if (!s->acc.pwd.empty() && !extra::PasswordPolicy::validate(s->acc.pwd).empty())
        return false;                        // 初始密码也要满足统一强度策略
    ensure_hashed(*s);                       // 外部传进来的明文密码在这里落成哈希
    students_.push_back(std::move(s));
    stu_index_[students_.back()->acc.id] = students_.size() - 1;
    save();
    return true;
}
bool GradeSystem::add_teacher(std::unique_ptr<Teacher> t) {
    if (!t || t->acc.id.empty() || teacher_index_.count(t->acc.id)) return false;
    if (!t->acc.pwd.empty() && !extra::PasswordPolicy::validate(t->acc.pwd).empty())
        return false;
    ensure_hashed(*t);
    teachers_.push_back(std::move(t));
    teacher_index_[teachers_.back()->acc.id] = teachers_.size() - 1;
    save();
    return true;
}
bool GradeSystem::add_admin(std::unique_ptr<Admin> a) {
    if (!a || a->acc.id.empty() || admin_index_.count(a->acc.id)) return false;
    if (!a->acc.pwd.empty() && !extra::PasswordPolicy::validate(a->acc.pwd).empty())
        return false;
    ensure_hashed(*a);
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

// 往学生的 grades 里写一条成绩，不落盘：set_score 和批量导入共用
bool GradeSystem::apply_score(Student& s, const std::string& exam_name,
                              const std::string& exam_date, const std::string& subject,
                              double score) {
    exam_record* er = nullptr;
    for (auto& e : s.grades)
        if (e.exam_name == exam_name) { er = &e; break; }
    if (!er) {
        s.grades.push_back({exam_name, exam_date, {}});
        er = &s.grades.back();
    }
    for (auto& g : er->grades)
        if (g.subject == subject) { g.score = score; return true; }
    er->grades.push_back({subject, score});
    return true;
}

bool GradeSystem::set_score(const std::string& stu_id, const std::string& exam_name,
                            const std::string& subject, double score) {
    if (score < 0.0 || score > 100.0) return false;      // 合法区间校验
    Student* s = find_student(stu_id);
    if (!s) return false;

    apply_score(*s, exam_name, now_date(), subject, score);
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
    // 教师的任教科目里也别留着一个已经删掉的科目
    for (auto& t : teachers_) {
        if (!t) continue;
        t->subjects.erase(std::remove(t->subjects.begin(), t->subjects.end(), s),
                          t->subjects.end());
    }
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
    // 教师的任教科目同步改名（改名后可能出现重复项，去重）
    for (auto& t : teachers_) {
        if (!t) continue;
        for (auto& s : t->subjects)
            if (s == a) s = b;
        std::vector<std::string> cleaned;
        for (const auto& s : t->subjects)
            if (std::find(cleaned.begin(), cleaned.end(), s) == cleaned.end())
                cleaned.push_back(s);
        t->subjects = std::move(cleaned);
    }
    save();
    return true;
}

// ============================================================
//  批量导入（A 提供，C 的导入导出用）
//
//  设计要点：
//   - 先把整批校验完，再统一写入，最后只 save() 一次（N 条记录 1 次落盘）；
//   - skip_bad = false（默认）全或无：任何一条不合格就一条都不写；
//   - 落盘失败回滚内存改动，避免"界面说成功、文件里没有"；
//   - 外部 CSV/TXT 的解析在业务层（C），这里只接收解析好的结构体。
// ============================================================
namespace {

// 校验一条学生记录；返回空串表示通过，否则是失败原因
std::string check_student_row(GradeSystem& sys, const Student& row,
                              const std::unordered_set<std::string>& seen) {
    const std::string id = trim_copy(row.acc.id);
    if (id.empty()) return "学号为空白";
    if (sys.find_student(id) != nullptr) return "学号已存在：" + id;
    if (seen.count(id) != 0) return "批次内学号重复：" + id;

    const std::string cid = trim_copy(row.class_id);
    if (!cid.empty() && sys.find_class(cid) == nullptr) return "班级不存在：" + cid;

    if (!row.acc.pwd.empty()) {
        const std::string policy = extra::PasswordPolicy::validate(row.acc.pwd);
        if (!policy.empty()) return "初始密码不符合强度要求：" + policy;
    }

    for (const auto& e : row.grades) {
        if (trim_copy(e.exam_name).empty()) return "考试名称为空白";
        for (const auto& g : e.grades) {
            if (trim_copy(g.subject).empty()) return "科目名称为空白";
            if (!(g.score >= 0.0 && g.score <= 100.0))
                return "分数超出 0~100：" + trim_copy(g.subject);
        }
    }
    return "";
}

// 校验一条教师记录；返回空串表示通过，否则是失败原因
std::string check_teacher_row(GradeSystem& sys, const Teacher& row,
                              const std::unordered_set<std::string>& seen) {
    const std::string id = trim_copy(row.acc.id);
    if (id.empty()) return "工号为空白";
    if (sys.find_teacher(id) != nullptr) return "工号已存在：" + id;
    if (seen.count(id) != 0) return "批次内工号重复：" + id;
    if (trim_copy(row.acc.name).empty()) return "姓名为空白";

    if (!row.acc.pwd.empty()) {
        const std::string policy = extra::PasswordPolicy::validate(row.acc.pwd);
        if (!policy.empty()) return "初始密码不符合强度要求：" + policy;
    }
    for (const auto& cid : row.teach_class_ids) {
        const std::string c = trim_copy(cid);
        if (!c.empty() && sys.find_class(c) == nullptr) return "任教班级不存在：" + c;
    }
    return "";
}

} // namespace

bool GradeSystem::import_students_batch(const std::vector<Student>& batch,
                                        ImportResult& result, bool skip_bad) {
    result = ImportResult{};
    result.total = batch.size();

    std::unordered_set<std::string> seen;
    std::vector<const Student*> accepted;

    for (std::size_t i = 0; i < batch.size(); ++i) {
        const Student& row = batch[i];
        const std::string reason = check_student_row(*this, row, seen);
        if (!reason.empty()) {
            const std::string id = trim_copy(row.acc.id);
            result.errors.push_back({i, id.empty() ? row.acc.name : id, reason});
            if (skip_bad) { ++result.skipped; continue; }
            return false;                       // 全或无：一条都不写
        }
        seen.insert(trim_copy(row.acc.id));
        accepted.push_back(&row);
    }
    if (accepted.empty()) return false;         // 全是坏行，没有可写的

    const std::size_t old_size = students_.size();
    for (const Student* row : accepted) {
        auto st = std::make_unique<Student>(*row);
        st->acc.id  = trim_copy(st->acc.id);
        st->class_id = trim_copy(st->class_id);
        ensure_hashed(*st);                  // 导入行里的明文密码同样落成哈希
        students_.push_back(std::move(st));
    }

    if (!save()) {                              // 落盘失败：回滚内存
        students_.resize(old_size);
        rebuild_index();
        result.imported = 0;
        result.skipped  = 0;
        result.errors.push_back({0, "", "落盘失败，本批未写入（请检查 data/ 目录是否可写）"});
        return false;
    }

    rebuild_index();
    result.imported = accepted.size();
    return true;
}

bool GradeSystem::import_teachers_batch(const std::vector<Teacher>& batch,
                                        ImportResult& result, bool skip_bad) {
    result = ImportResult{};
    result.total = batch.size();

    std::unordered_set<std::string> seen;
    std::vector<const Teacher*> accepted;

    for (std::size_t i = 0; i < batch.size(); ++i) {
        const Teacher& row = batch[i];
        const std::string reason = check_teacher_row(*this, row, seen);
        if (!reason.empty()) {
            const std::string id = trim_copy(row.acc.id);
            result.errors.push_back({i, id.empty() ? row.acc.name : id, reason});
            if (skip_bad) { ++result.skipped; continue; }
            return false;                       // 全或无：一条都不写
        }
        seen.insert(trim_copy(row.acc.id));
        accepted.push_back(&row);
    }
    if (accepted.empty()) return false;

    const std::size_t old_size = teachers_.size();
    for (const Teacher* row : accepted) {
        auto t = std::make_unique<Teacher>(*row);
        t->acc.id = trim_copy(t->acc.id);
        t->acc.name = trim_copy(t->acc.name);

        // 任教科目 / 任教班级：去空白、去重、丢空项
        std::vector<std::string> subjects;
        for (const auto& s : t->subjects) {
            const std::string v = trim_copy(s);
            if (!v.empty() && std::find(subjects.begin(), subjects.end(), v) == subjects.end())
                subjects.push_back(v);
        }
        t->subjects = std::move(subjects);
        std::vector<std::string> classes;
        for (const auto& c : t->teach_class_ids) {
            const std::string v = trim_copy(c);
            if (!v.empty() && std::find(classes.begin(), classes.end(), v) == classes.end())
                classes.push_back(v);
        }
        t->teach_class_ids = std::move(classes);

        ensure_hashed(*t);                  // 导入行里的明文密码同样落成哈希
        teachers_.push_back(std::move(t));
    }

    if (!save()) {                           // 落盘失败：回滚内存
        teachers_.resize(old_size);
        rebuild_index();
        result.imported = 0;
        result.skipped = 0;
        result.errors.push_back({0, "", "落盘失败，本批未写入（请检查 data/ 目录是否可写）"});
        return false;
    }

    rebuild_index();
    result.imported = accepted.size();
    return true;
}

bool GradeSystem::import_scores_batch(const std::vector<score_row>& batch,
                                      ImportResult& result, bool skip_bad) {
    result = ImportResult{};
    result.total = batch.size();

    struct pending {
        Student* stu;
        const score_row* row;
    };
    std::vector<pending> accepted;
    std::unordered_set<std::string> seen;

    for (std::size_t i = 0; i < batch.size(); ++i) {
        const score_row& r = batch[i];
        const std::string stu_id = trim_copy(r.stu_id);
        const std::string exam   = trim_copy(r.exam_name);
        const std::string subj   = trim_copy(r.subject);
        Student* stu = find_student(stu_id);

        std::string reason;
        if (stu == nullptr)                       reason = "学号不存在：" + stu_id;
        else if (exam.empty())                    reason = "考试名称为空白";
        else if (subj.empty())                    reason = "科目名称为空白";
        else if (!(r.score >= 0.0 && r.score <= 100.0)) reason = "分数超出 0~100";
        else {
            const std::string key = stu_id + '\x1f' + exam + '\x1f' + subj;
            if (!seen.insert(key).second)
                reason = "批次内重复：同一学生 / 同一考试 / 同一科目";
        }

        if (!reason.empty()) {
            result.errors.push_back({i, stu_id + " / " + exam + " / " + subj, reason});
            if (skip_bad) { ++result.skipped; continue; }
            return false;                         // 全或无：一条都不写
        }
        accepted.push_back({stu, &r});
    }
    if (accepted.empty()) return false;

    // 落盘失败要能回滚，先记下受影响学生原来的成绩
    std::unordered_map<Student*, std::vector<exam_record>> backup;
    for (const auto& p : accepted)
        if (backup.count(p.stu) == 0) backup[p.stu] = p.stu->grades;

    for (const auto& p : accepted) {
        const std::string date = trim_copy(p.row->exam_date).empty()
                                     ? now_date()
                                     : trim_copy(p.row->exam_date);
        apply_score(*p.stu, trim_copy(p.row->exam_name), date,
                    trim_copy(p.row->subject), p.row->score);
    }

    if (!save()) {
        for (auto& kv : backup) kv.first->grades = std::move(kv.second);
        result.imported = 0;
        result.skipped  = 0;
        result.errors.push_back({0, "", "落盘失败，本批未写入（请检查 data/ 目录是否可写）"});
        return false;
    }

    result.imported = accepted.size();
    return true;
}

// ============================================================
//  账号资料维护（A 提供，C 的管理员端用）
//
//  说明：这里不写审计日志 —— 管理员端的动作应由调用方在操作前调 append_log()，
//  日志会随这里内部的 save() 一起落盘（见 GradeSystem.h 的注释）。
// ============================================================
bool GradeSystem::update_student_profile(const std::string& id, const std::string& name,
                                         const std::string& gender, const std::string& grade,
                                         const std::string& phone) {
    Student* s = find_student(trim_copy(id));
    if (!s) return false;

    s->acc.name = trim_copy(name);          // 整表覆盖：传空串即清空该字段
    s->gender   = trim_copy(gender);
    s->grade    = trim_copy(grade);
    s->phone    = trim_copy(phone);
    save();
    return true;
}

bool GradeSystem::update_teacher_profile(const std::string& id, const std::string& name) {
    Teacher* t = find_teacher(trim_copy(id));
    if (!t) return false;

    t->acc.name = trim_copy(name);
    save();
    return true;
}

bool GradeSystem::set_teacher_subjects(const std::string& id,
                                       const std::vector<std::string>& subjects) {
    Teacher* t = find_teacher(trim_copy(id));
    if (!t) return false;

    std::vector<std::string> cleaned;
    for (const auto& raw : subjects) {
        const std::string subject = trim_copy(raw);
        if (subject.empty()) continue;      // 空项直接丢掉
        if (std::find(cleaned.begin(), cleaned.end(), subject) == cleaned.end())
            cleaned.push_back(subject);     // 去重，保留首次出现的顺序
    }
    t->subjects = std::move(cleaned);
    save();
    return true;
}

bool GradeSystem::remove_teacher(const std::string& id) {
    const std::string tid = trim_copy(id);
    auto it = teacher_index_.find(tid);
    if (it == teacher_index_.end()) return false;

    // 末尾交换法，O(1) 删除（与 remove_student 一致）
    const std::size_t idx = it->second;
    const std::size_t last = teachers_.size() - 1;
    if (idx != last) {
        std::swap(teachers_[idx], teachers_[last]);
        teacher_index_[teachers_[idx]->acc.id] = idx;
    }
    teachers_.pop_back();
    teacher_index_.erase(tid);

    // 级联：他当班主任的班级要清掉 head_teacher_id，否则班级指向不存在的教师
    for (auto& c : classes_)
        if (c.head_teacher_id == tid) c.head_teacher_id.clear();

    save();
    return true;
}

bool GradeSystem::remove_admin(const std::string& id) {
    const std::string aid = trim_copy(id);
    auto it = admin_index_.find(aid);
    if (it == admin_index_.end()) return false;
    if (admins_.size() <= 1) return false;  // 至少保留一个管理员，否则没人能管理系统

    const std::size_t idx = it->second;
    const std::size_t last = admins_.size() - 1;
    if (idx != last) {
        std::swap(admins_[idx], admins_[last]);
        admin_index_[admins_[idx]->acc.id] = idx;
    }
    admins_.pop_back();
    admin_index_.erase(aid);
    save();
    return true;
}

