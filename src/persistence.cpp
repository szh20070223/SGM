#include "GradeSystem.h"
#include "json.hpp"
#include <fstream>
#include <iostream>
#include <filesystem>
#include <system_error>

using nlohmann::json;

// ---------- 各结构序列化 ----------
void to_json(json& j, const grade_ele& g) {
    j = json{{"subject", g.subject}, {"score", g.score}};
}
void from_json(const json& j, grade_ele& g) {
    g.subject = j.value("subject", "");
    g.score   = j.value("score", 0.0);
}

void to_json(json& j, const exam_record& e) {
    j = json{{"exam_name", e.exam_name}, {"date", e.date}, {"grades", e.grades}};
}
void from_json(const json& j, exam_record& e) {
    e.exam_name = j.value("exam_name", "");
    e.date      = j.value("date", "");
    e.grades    = j.value("grades", std::vector<grade_ele>{});
}

void to_json(json& j, const account_info& a) {
    j = json{{"id", a.id}, {"name", a.name}, {"pwd", a.pwd},
             {"disabled", a.disabled}, {"login_history", a.login_history},
             {"failed_login_attempts", a.failed_login_attempts},
             {"locked", a.locked}};
}

void from_json(const json& j, account_info& a) {
    a.id            = j.value("id", "");
    a.name          = j.value("name", "");
    a.pwd           = j.value("pwd", "");
    a.disabled      = j.value("disabled", false);
    a.login_history = j.value("login_history", std::vector<std::string>{});
    a.failed_login_attempts = j.value("failed_login_attempts", 0);
    a.locked        = j.value("locked", false);
}

void to_json(json& j, const class_info& c) {
    j = json{{"class_id", c.class_id}, {"class_name", c.class_name},
             {"grade", c.grade}, {"head_teacher_id", c.head_teacher_id}};
}
void from_json(const json& j, class_info& c) {
    c.class_id        = j.value("class_id", "");
    c.class_name      = j.value("class_name", "");
    c.grade           = j.value("grade", "");
    c.head_teacher_id = j.value("head_teacher_id", "");
}

void to_json(json& j, const log_entry& l) {
    j = json{{"time", l.time}, {"user_id", l.user_id}, {"role", l.role},
             {"action", l.action}, {"detail", l.detail}};
}
void from_json(const json& j, log_entry& l) {
    l.time    = j.value("time", "");
    l.user_id = j.value("user_id", "");
    l.role    = j.value("role", "");
    l.action  = j.value("action", "");
    l.detail  = j.value("detail", "");
}

// 三类用户分别序列化（分文件存储，避免多态混合）
void to_json(json& j, const Student& s) {
    j = json{{"acc", s.acc}, {"gender", s.gender}, {"grade", s.grade},
             {"class_id", s.class_id}, {"phone", s.phone}, {"grades", s.grades}};
}
void from_json(const json& j, Student& s) {
    s.acc      = j.value("acc", account_info{});
    s.gender   = j.value("gender", "");
    s.grade    = j.value("grade", "");
    s.class_id = j.value("class_id", "");
    s.phone    = j.value("phone", "");
    s.grades   = j.value("grades", std::vector<exam_record>{});
}

void to_json(json& j, const Teacher& t) {
    j = json{{"acc", t.acc}, {"teach_class_ids", t.teach_class_ids},
             {"subjects", t.subjects}};
}
void from_json(const json& j, Teacher& t) {
    t.acc             = j.value("acc", account_info{});
    t.teach_class_ids = j.value("teach_class_ids", std::vector<std::string>{});
    t.subjects        = j.value("subjects", std::vector<std::string>{});
}

void to_json(json& j, const Admin& a) { j = json{{"acc", a.acc}}; }
void from_json(const json& j, Admin& a) { a.acc = j.value("acc", account_info{}); }

// ---------- load ----------
template <typename T>
static bool read_user_file(const std::string& f, std::vector<std::unique_ptr<T>>& out,
                           std::vector<T>& raw) {
    std::ifstream in(f);
    if (!in) return true;                  // 文件不存在 = 空数据，不算失败
    try {
        json j; in >> j;
        raw = j.get<std::vector<T>>();
        out.clear();
        for (auto& r : raw) out.push_back(std::make_unique<T>(std::move(r)));
        return true;
    } catch (const std::exception& e) {
        std::cerr << "[load] " << f << " 解析失败: " << e.what() << "\n";
        return false;
    }
}

// 普通数组文件（班级 / 科目 / 日志）：文件不存在算空数据，解析失败才算失败
template <typename T>
static bool read_array_file(const std::string& f, std::vector<T>& out) {
    std::ifstream in(f);
    if (!in) return true;
    try {
        json j; in >> j;
        out = j.get<std::vector<T>>();
        return true;
    } catch (const std::exception& e) {
        std::cerr << "[load] " << f << " 解析失败: " << e.what() << "\n";
        return false;
    }
}

bool GradeSystem::poison_load(const std::string& file, const std::string& reason) {
    save_blocked_ = true;                  // 关键：本次启动一律不再写盘
    std::cerr << "\n[数据保护] " << file << "：" << reason << "\n"
              << "[数据保护] 本次启动已禁止写盘，避免把原始数据覆盖成空。\n";

    // 尽力留一份 .bak 供人工恢复；备份失败不影响"禁止写盘"的结论
    std::error_code ec;
    const std::string bak = file + ".bak";
    std::filesystem::copy_file(file, bak,
                               std::filesystem::copy_options::overwrite_existing, ec);
    if (ec)
        std::cerr << "[数据保护] 备份失败（" << ec.message()
                  << "），请先手动备份 " << file << "\n";
    else
        std::cerr << "[数据保护] 已备份为 " << bak << "\n";
    return false;
}

bool GradeSystem::load_students(const std::string& f) {
    std::vector<Student> raw;
    if (read_user_file<Student>(f, students_, raw)) return true;
    return poison_load(f, "学生文件解析失败");
}
bool GradeSystem::load_teachers(const std::string& f) {
    std::vector<Teacher> raw;
    if (read_user_file<Teacher>(f, teachers_, raw)) return true;
    return poison_load(f, "教师文件解析失败");
}
bool GradeSystem::load_admins(const std::string& f) {
    std::vector<Admin> raw;
    if (read_user_file<Admin>(f, admins_, raw)) return true;
    return poison_load(f, "管理员文件解析失败");
}

bool GradeSystem::load(const std::string& dir) {
    data_dir_ = dir;
    save_blocked_ = false;                 // 重新 load 时重置保护开关
    students_.clear(); teachers_.clear(); admins_.clear();
    classes_.clear(); subjects_.clear(); logs_.clear();

    bool ok = true;
    ok &= load_students(dir + "/students.json");
    ok &= load_teachers(dir + "/teachers.json");
    ok &= load_admins  (dir + "/admins.json");

    // 班级 / 科目 / 日志：分别判断，坏哪个就备份哪个
    if (!read_array_file(dir + "/classes.json", classes_)) {
        poison_load(dir + "/classes.json", "班级文件解析失败");
        ok = false;
    }
    if (!read_array_file(dir + "/subjects.json", subjects_)) {
        poison_load(dir + "/subjects.json", "科目文件解析失败");
        ok = false;
    }
    if (!read_array_file(dir + "/logs.json", logs_)) {
        poison_load(dir + "/logs.json", "日志文件解析失败");
        ok = false;
    }
    trim_logs();                           // 手工塞进来的超大日志也按上限收敛

    rebuild_index();
    return ok;                             // 任一文件损坏都返回 false
}

// ---------- save ----------
namespace {

// 原子写：先写 <file>.tmp，再整体替换正式文件。
// 中途崩溃只会留下 .tmp，正式文件仍是上一次的完整内容，不会被截断成半截 JSON。
bool write_json_file(const std::string& path, const json& data) {
    const std::string tmp = path + ".tmp";
    std::error_code ec;

    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) {
            std::cerr << "[save] 无法写入 " << tmp << "（目录不可写？）\n";
            return false;
        }
        out << data.dump(2);
        out.flush();
        if (!out) {
            std::cerr << "[save] 写入失败 " << tmp << "（磁盘满或权限不足）\n";
            out.close();
            std::filesystem::remove(tmp, ec);
            return false;
        }
        out.close();
        if (!out) {
            std::cerr << "[save] 关闭文件失败 " << tmp << "\n";
            std::filesystem::remove(tmp, ec);
            return false;
        }
    }

    std::filesystem::rename(tmp, path, ec);
    if (ec) {   // 目标已存在时某些平台 rename 会失败：退化为"先删再改名"
        std::error_code ignored;
        std::filesystem::remove(path, ignored);
        std::filesystem::rename(tmp, path, ec);
        if (ec) {
            std::cerr << "[save] 替换 " << path << " 失败：" << ec.message() << "\n";
            std::filesystem::remove(tmp, ignored);
            return false;
        }
    }
    return true;
}

} // namespace

bool GradeSystem::save() const {
    if (save_blocked_) {
        std::cerr << "[save] 已拒绝：本次启动时发现有数据文件损坏，"
                     "为避免覆盖原始数据，请先修复或清理 data/ 目录\n";
        return false;
    }

    try {
        std::filesystem::create_directories(data_dir_);

        json js = json::array();
        for (auto& p : students_) js.push_back(*p);
        if (!write_json_file(data_dir_ + "/students.json", js)) return false;

        json jt = json::array();
        for (auto& p : teachers_) jt.push_back(*p);
        if (!write_json_file(data_dir_ + "/teachers.json", jt)) return false;

        json ja = json::array();
        for (auto& p : admins_) ja.push_back(*p);
        if (!write_json_file(data_dir_ + "/admins.json", ja)) return false;

        if (!write_json_file(data_dir_ + "/classes.json", json(classes_))) return false;
        if (!write_json_file(data_dir_ + "/subjects.json", json(subjects_))) return false;
        if (!write_json_file(data_dir_ + "/logs.json", json(logs_))) return false;
        return true;
    } catch (const std::exception& e) {
        std::cerr << "[save] 失败: " << e.what() << "\n";
        return false;
    }
}