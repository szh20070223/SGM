// ============================================================
//  extra_selftest.cpp —— C 层模块自测（不加入 t 库）
//
//  单独编译示例（在仓库根目录、VS 开发者命令行下）：
//    cl /nologo /std:c++17 /utf-8 /EHsc /MDd /Iinclude /Isrc/business ^
//       tests/extra_selftest.cpp build/t.lib /Fe:build/extra_selftest.exe
//  运行：
//    build/extra_selftest.exe
//
//  覆盖：密码策略、ASCII 图表、日志检索、导入（BOM/3-6-7 列/坏行/默认密码）、
//        成绩导入（4-5 列/覆盖/重复）、报表与导出、备份恢复、A 可选接口探测。
// ============================================================
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "GradeSystem.h"
#include "extra/backup.h"
#include "extra/core_compat.h"
#include "extra/import_export.h"
#include "extra/log_center.h"
#include "extra/security.h"
#include "extra/visualize.h"
#include "model.h"

namespace fs = std::filesystem;

namespace {

int g_pass = 0;
int g_fail = 0;

void check(bool condition, const std::string& name) {
    if (condition) {
        ++g_pass;
        std::cout << "PASS  " << name << "\n";
    } else {
        ++g_fail;
        std::cout << "FAIL  " << name << "\n";
    }
}

void section(const std::string& name) {
    std::cout << "\n== " << name << " ==\n";
}

void write_file(const fs::path& path, const std::string& content, bool bom = false) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (bom) out.write("\xEF\xBB\xBF", 3);
    out << content;
}

std::string read_file(const std::string& path) {
    std::ifstream in(fs::path(path), std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)),
                       std::istreambuf_iterator<char>());
}

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

bool has_issue_line(const extra::ImportReport& report, std::size_t line) {
    for (const extra::ImportIssue& issue : report.issues)
        if (issue.line == line) return true;
    return false;
}

double score_of(GradeSystem& sys, const std::string& id,
                const std::string& exam, const std::string& subject) {
    Student* student = sys.find_student(id);
    if (student == nullptr) return -1.0;
    for (const exam_record& e : student->grades) {
        if (e.exam_name != exam) continue;
        for (const grade_ele& g : e.grades) {
            if (g.subject == subject) return g.score;
        }
    }
    return -1.0;
}

bool add_student(GradeSystem& sys, const std::string& id,
                 const std::string& name, const std::string& class_id) {
    auto s = std::make_unique<Student>();
    s->acc.id = id;
    s->acc.name = name;
    s->acc.pwd = "pass1234";
    s->gender = "男";
    s->grade = "2024";
    s->class_id = class_id;
    s->phone = "13000000000";
    return sys.add_student(std::move(s));
}

// 用于验证 A 的可选接口探测（不依赖真实 GradeSystem 是否已有这些方法）
struct FakeAllAdmins {
    std::vector<std::unique_ptr<Admin>> admins;
    const std::vector<std::unique_ptr<Admin>>& all_admins() const { return admins; }
};

struct FakeUnlock {
    bool called = false;
    bool unlock_account(Role, const std::string&) {
        called = true;
        return true;
    }
};

struct FakeLock {
    bool is_locked(Role, const std::string&) const { return true; }
    int failed_login_attempts(Role, const std::string&) const { return 2; }
};

struct FakeClearLogs {
    bool clear_logs() { return true; }
};

} // namespace

int main() {
    std::cout << std::unitbuf;
    const std::string stamp = std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count());
    const std::string base = "extra_selftest_" + stamp;
    const std::string data_dir = base + "/data";
    const std::string exports_dir = base + "/exports";
    const std::string backups_dir = base + "/backups";

    std::error_code ec;
    fs::create_directories(base, ec);
    if (ec) {
        std::cerr << "cannot create test dir: " << ec.message() << "\n";
        return 2;
    }

    // ---------------- 密码策略 ----------------
    section("password policy");
    check(extra::PasswordPolicy::validate("admin123").empty(),
          "valid password admin123");
    check(!extra::PasswordPolicy::validate("12345678").empty(),
          "reject no-letter password");
    check(!extra::PasswordPolicy::validate("abcdefgh").empty(),
          "reject no-digit password");
    check(!extra::PasswordPolicy::validate("abc 1234").empty(),
          "reject password with space");
    check(!extra::PasswordPolicy::validate("abc123").empty(),
          "reject short password");
    check(extra::PasswordPolicy::strength_label("Passw0rd!234") == "强",
          "strength label strong");
    check(extra::PasswordPolicy::strength_label("abcd1234") == "中",
          "strength label medium");

    // ---------------- 图表 ----------------
    section("visualizer");
    extra::Visualizer visualizer;
    const std::string bar = visualizer.bar_chart(
        {{"高等数学", 80.0}, {"英语", 70.0}}, "各科平均分");
    check(contains(bar, "*"), "bar chart uses * by default");
    check(contains(bar, "高等数学") && contains(bar, "80.0"),
          "bar chart keeps label and value");
    const std::string pie =
        visualizer.pie_chart({{"优秀", 2.0}, {"及格", 3.0}}, "等级分布");
    check(contains(pie, "优秀") && contains(pie, "40.0%"),
          "pie chart prints legend and percent");
    const std::string hist =
        visualizer.histogram({60.0, 70.0, 80.0, 90.0}, 4, "分数分布");
    check(contains(hist, "|") && contains(hist, "["),
          "histogram prints bars and ranges");

    // ---------------- A 的日志检索 ----------------
    section("log center");
    const std::vector<log_entry> sample_logs = {
        {"2026-12-15 10:00:00", "admin", "管理员", "login", "登录成功"},
        {"2026-12-15 11:00:00", "S1", "学生", "set_score", "录入成绩"},
        {"2026-12-16 09:00:00", "T1", "教师", "x", "其他"}};
    extra::LogFilter filter;
    filter.account = "s1";
    const auto account_hits = extra::LogCenter::filter(sample_logs, filter);
    check(account_hits.size() == 1 && account_hits[0].action == "set_score",
          "log filter by account");
    filter = extra::LogFilter{};
    filter.keyword = "login";
    check(extra::LogCenter::filter(sample_logs, filter).size() == 1,
          "log filter by keyword");
    filter = extra::LogFilter{};
    filter.from = "2026-12-15";
    filter.to = "2026-12-15";
    check(extra::LogCenter::filter(sample_logs, filter).size() == 2,
          "log filter by date range");
    check(extra::LogCenter::valid_time_bound("2026-12-15") &&
              extra::LogCenter::valid_time_bound("2026-12-15 10:00:00"),
          "valid time bounds");
    check(!extra::LogCenter::valid_time_bound("2026-12-15 10:00"),
          "reject malformed time bound");
    check(!extra::LogCenter::valid_range("2026-12-16", "2026-12-15"),
          "reject reversed date range");

    // ---------------- A 尚未补齐的接口探测 ----------------
    section("optional core interfaces");
    FakeAllAdmins fake_admins;
    fake_admins.admins.push_back(std::make_unique<Admin>());
    fake_admins.admins.push_back(std::make_unique<Admin>());
    std::vector<Admin*> collected;
    check(extra::core_compat::collect_admins(fake_admins, collected) &&
              collected.size() == 2,
          "detect optional all_admins");
    FakeAllAdmins empty_admins;
    check(extra::core_compat::collect_admins(empty_admins, collected) &&
              collected.empty(),
          "collect empty all_admins");
    FakeUnlock fake_unlock;
    bool supported = false;
    check(extra::core_compat::call_unlock_account(
              fake_unlock, Role::Student, "S1", supported) &&
              supported && fake_unlock.called,
          "detect optional unlock_account");
    FakeLock fake_lock;
    supported = false;
    check(extra::core_compat::query_is_locked(fake_lock, Role::Student, "S1",
                                             supported) &&
              supported,
          "detect optional is_locked");
    supported = false;
    check(extra::core_compat::query_failed_login_attempts(
              fake_lock, Role::Student, "S1", supported) == 2 &&
              supported,
          "detect optional failed_login_attempts");
    FakeClearLogs fake_clear;
    check(extra::core_compat::call_clear_logs(fake_clear, supported) &&
              supported,
          "detect optional clear_logs");

    // ---------------- 数据准备 ----------------
    section("seed");
    GradeSystem sys;
    check(sys.load(data_dir), "load empty data dir");
    auto admin = std::make_unique<Admin>();
    admin->acc.id = "admin";
    admin->acc.name = "管理员";
    admin->acc.pwd = "admin123";
    check(sys.add_admin(std::move(admin)), "add admin");
    check(sys.add_class({"C1", "计科2401", "2024", ""}), "add class C1");
    check(sys.add_class({"C2", "计科2402", "2024", ""}), "add class C2");
    check(sys.add_subject("高等数学"), "add subject math");
    check(sys.add_subject("英语"), "add subject english");
    check(add_student(sys, "S1", "张三", "C1"), "add student S1");
    check(add_student(sys, "S2", "李四", "C1"), "add student S2");
    check(add_student(sys, "S3", "王五", "C2"), "add student S3");
    check(sys.set_score("S1", "期中", "高等数学", 80.0) &&
              sys.set_score("S1", "期中", "英语", 90.0),
          "seed S1 scores");
    check(sys.set_score("S2", "期中", "高等数学", 60.0) &&
              sys.set_score("S2", "期中", "英语", 70.0),
          "seed S2 scores");
    check(sys.set_score("S3", "期中", "高等数学", 100.0) &&
              sys.set_score("S3", "期中", "英语", 50.0),
          "seed S3 scores");
    sys.append_log("admin", "管理员", "seed", "单元测试准备");
    check(sys.save(), "save seed data");

    // ---------------- 报表与导出 ----------------
    section("reports and exports");
    check(contains(extra::DataExporter::student_list_report(sys, "C1"), "S1") &&
              !contains(extra::DataExporter::student_list_report(sys, "C1"), "S3"),
          "student report respects class scope");
    check(contains(extra::DataExporter::student_list_report(sys, ""), "S3"),
          "student report all scope");
    const std::string sheet =
        extra::DataExporter::score_sheet_report(sys, "C1", "期中");
    check(contains(sheet, "S1") && contains(sheet, "170.0") &&
              contains(sheet, "130.0"),
          "score sheet has totals");
    const std::string stats =
        extra::DataExporter::statistics_report(sys, "C1", "期中");
    check(contains(stats, "70.0") && contains(stats, "80.0") &&
              contains(stats, "150.0"),
          "statistics report values");
    const std::string ranking = extra::DataExporter::ranking_report(
        sys, "C1", "期中", extra::RankingKind::Total, "", true);
    check(contains(ranking, "S1") && contains(ranking, "S2") &&
              ranking.find("S1") < ranking.find("S2"),
          "ranking report uses B rank order");

    extra::DataExporter exporter(exports_dir);
    const extra::ExportResult students_out =
        exporter.export_students(sys, "C1");
    check(students_out.ok && fs::exists(students_out.path),
          "export students file exists");
    check(fs::path(students_out.path).parent_path().filename() == "students",
          "students export category dir");
    const std::string student_bytes = read_file(students_out.path);
    check(student_bytes.size() >= 3 && student_bytes[0] == '\xEF' &&
              student_bytes[1] == '\xBB' && student_bytes[2] == '\xBF',
          "export file has UTF-8 BOM");
    check(contains(student_bytes, "S1") && contains(student_bytes, "李四"),
          "export students content");

    check(exporter.export_scores(sys, "C1", "期中").ok,
          "export scores file");
    check(exporter.export_ranking(sys, "C1", "期中", extra::RankingKind::Total,
                                  "", true).ok,
          "export ranking file");
    check(exporter.export_statistics(sys, "C1", "期中").ok,
          "export statistics file");
    check(!exporter.export_students(sys, "NO_SUCH_CLASS").ok,
          "export students rejects missing class");
    check(!exporter.export_scores(sys, "C1", "NO_SUCH_EXAM").ok,
          "export scores rejects missing exam");

    const std::vector<log_entry> seed_logs = sys.recent_logs(0);
    check(!seed_logs.empty(), "core has logs");
    check(exporter.export_logs(seed_logs, "全部日志").ok,
          "export logs file");
    check(exporter.write_student_template().ok &&
              exporter.write_teacher_template().ok &&
              exporter.write_score_template().ok,
          "write import templates");
    check(contains(extra::DataExporter::log_report(seed_logs, "x"), "seed"),
          "log report prints entries");

    // ---------------- 备份与恢复 ----------------
    section("backup and restore");
    extra::BackupManager backup(backups_dir);
    std::string backup_error;
    const std::string backup_path = backup.create_backup(sys, backup_error);
    check(!backup_path.empty() && fs::is_directory(backup_path),
          "create backup directory");
    check(fs::exists(fs::path(backup_path) / "students.json") &&
              fs::exists(fs::path(backup_path) / "logs.json"),
          "backup contains JSON files");
    check(fs::exists(fs::path(backup_path) / "backup_info.txt"),
          "backup has manifest");
    check(!backup.list_backups().empty(), "list backups");
    check(backup.create_backup(sys, backup_error, "pre_restore").size() > 0,
          "create labelled backup");

    check(sys.remove_student("S3"), "mutate before restore (remove S3)");
    check(sys.set_score("S1", "期中", "高等数学", 50.0),
          "mutate before restore (change score)");
    check(add_student(sys, "S999", "临时", "C1"), "mutate before restore (add)");
    check(backup.restore_backup(sys, backup_path, backup_error),
          "restore backup");
    if (!backup_error.empty())
        std::cout << "  restore error: " << backup_error << "\n";
    check(sys.find_student("S3") != nullptr, "restore student S3");
    check(sys.find_student("S999") == nullptr, "restore removes S999");
    check(score_of(sys, "S1", "期中", "高等数学") == 80.0,
          "restore old score");

    const fs::path corrupt = fs::path(backups_dir) / "corrupt_backup";
    fs::create_directories(corrupt, ec);
    for (const char* name : {"students.json", "teachers.json", "admins.json",
                             "classes.json", "subjects.json", "logs.json"}) {
        fs::copy_file(fs::path(backup_path) / name, corrupt / name,
                      fs::copy_options::overwrite_existing, ec);
    }
    write_file(corrupt / "students.json", "{ this is not json\n");
    std::string corrupt_error;
    check(!backup.restore_backup(sys, corrupt.u8string(), corrupt_error),
          "restore rejects corrupt backup");
    check(sys.find_student("S1") != nullptr,
          "corrupt restore leaves current data untouched");

    // ---------------- 导入学生 ----------------
    section("import students");
    const std::string student_file = base + "/students_import.csv";
    write_file(student_file,
               "学号,姓名,性别,年级,班级,电话,初始密码\n"
               "# 带问题的学生导入\n"
               "S101,李四,男,2024,C1,13000000001,Pass1234\n"
               "坏学号,王五,男,2024,C1,13000000002,Pass1234\n"
               "S101,赵六,男,2024,C1,13000000003,Pass1234\n"
               "S103,赵六,男,2024,NO_SUCH,13000000004,Pass1234\n"
               "S104,钱七,男,2024,C1,13000000005,123\n",
               true);
    extra::DataImporter importer;
    extra::ImportReport report = importer.import_students(sys, student_file, false);
    check(report.file_ok && report.data_rows == 5 && report.aborted &&
              report.imported == 0 && report.bad_rows == 4,
          "student import all-or-nothing aborts");
    check(has_issue_line(report, 4) && has_issue_line(report, 5) &&
              has_issue_line(report, 6) && has_issue_line(report, 7),
          "student import line numbers");
    check(contains(report.summary(), "第 4 行"), "student import summary has line");
    check(sys.find_student("S101") == nullptr,
          "aborted import wrote nothing");

    report = importer.import_students(sys, student_file, true);
    check(report.imported == 1 && report.bad_rows == 4 &&
              sys.find_student("S101") != nullptr,
          "student import skip_bad imports good row");
    check(sys.find_student("S101") != nullptr &&
              sys.find_student("S101")->check_password("Pass1234"),
          "imported student password works");
    check(sys.find_student("S104") == nullptr,
          "weak-password row not imported");

    const std::string default_file = base + "/students_default.csv";
    write_file(default_file,
               "学号,姓名,班级\n"
               "S102,\"王,五\",C1\n"
               "S106,赵七,男,2024,C2,13000000006\n",
               true);
    report = importer.import_students(sys, default_file, false);
    check(report.imported == 2 && report.ok(),
          "student import 3/6 column with defaults");
    check(sys.find_student("S102")->acc.name == "王,五",
          "quoted CSV field with comma");
    check(sys.find_student("S102")->check_password("Student123") &&
              sys.find_student("S106")->check_password("Student123"),
          "default initial password");

    // ---------------- 导入教师 ----------------
    section("import teachers");
    const std::string teacher_file = base + "/teachers_import.csv";
    write_file(teacher_file,
               "工号,姓名,初始密码,任教科目,任教班级\n"
               "# 带问题的教师导入\n"
               "T101,张老师,Pass1234,高等数学/英语,C1/C2\n"
               "T102,李老师,,英语,C1\n"
               "T103,王老师,123,语文,C1\n"
               "T104,赵老师,Pass1234,语文,NO_SUCH\n"
               "T101,重复,Pass1234,语文,C1\n",
               true);
    report = importer.import_teachers(sys, teacher_file, false);
    check(report.file_ok && report.data_rows == 5 && report.aborted &&
              report.imported == 0 && report.bad_rows == 3,
          "teacher import all-or-nothing aborts");
    check(has_issue_line(report, 5) && has_issue_line(report, 6) &&
              has_issue_line(report, 7),
          "teacher import line numbers");
    check(sys.find_teacher("T101") == nullptr,
          "aborted teacher import wrote nothing");
    report = importer.import_teachers(sys, teacher_file, true);
    check(report.imported == 2 && sys.find_teacher("T101") != nullptr &&
              sys.find_teacher("T102") != nullptr,
          "teacher import skip_bad imports good rows");
    check(sys.find_teacher("T101") != nullptr &&
              sys.find_teacher("T101")->subjects.size() == 2 &&
              sys.find_teacher("T101")->teach_class_ids.size() == 2,
          "teacher import subjects/classes split by /");
    check(sys.find_teacher("T102") != nullptr &&
              sys.find_teacher("T102")->check_password("Teacher123") &&
              sys.find_teacher("T102")->teach_class_ids.size() == 1 &&
              sys.find_teacher("T102")->teach_class_ids[0] == "C1",
          "teacher default password and optional columns");
    check(sys.find_teacher("T103") == nullptr && sys.find_teacher("T104") == nullptr,
          "teacher bad rows not imported");

    // ---------------- 导入成绩 ----------------
    section("import scores");
    const std::string score_file = base + "/scores_import.csv";
    write_file(score_file,
               "学号,考试名称,考试日期,科目,成绩\n"
               "S101,期中,2026-12-15,高等数学,88\n"
               "S101,期中,,英语,92\n"
               "S102,期中,2026-12-15,高等数学,120\n"
               "NOEXIST,期中,2026-12-15,高等数学,70\n"
               "S101,期中,2026-12-15,高等数学,80\n",
               true);
    report = importer.import_scores(sys, score_file, false);
    check(report.file_ok && report.data_rows == 5 && report.aborted &&
              report.imported == 0,
          "score import all-or-nothing aborts");
    check(has_issue_line(report, 4) && has_issue_line(report, 5) &&
              has_issue_line(report, 6),
          "score import line numbers");
    report = importer.import_scores(sys, score_file, true);
    check(report.imported == 2, "score import skip_bad");
    check(score_of(sys, "S101", "期中", "高等数学") == 88.0,
          "score import overwrites existing subject");
    check(score_of(sys, "S101", "期中", "英语") == 92.0,
          "score import 4-column format");

    // ---------------- 登录锁定（仅学生账号）----------------
    section("login lockout (students only)");
    check(!sys.is_locked(Role::Student, "S1"), "student starts unlocked");
    check(sys.login(Role::Student, "S1", "wrong123") == nullptr &&
              sys.login(Role::Student, "S1", "wrong123") == nullptr,
          "student two wrong attempts");
    check(!sys.is_locked(Role::Student, "S1") &&
              sys.failed_login_attempts(Role::Student, "S1") == 2,
          "student not locked after 2 failures");
    check(sys.login(Role::Student, "S1", "wrong123") == nullptr &&
              sys.is_locked(Role::Student, "S1") &&
              sys.failed_login_attempts(Role::Student, "S1") == 3,
          "student locked after 3 failures");
    check(sys.login(Role::Student, "S1", "pass1234") == nullptr,
          "locked student rejected even with correct password");
    check(sys.unlock_account(Role::Student, "S1") &&
              !sys.is_locked(Role::Student, "S1"),
          "unlock student");
    check(sys.login(Role::Student, "S1", "pass1234") != nullptr &&
              sys.failed_login_attempts(Role::Student, "S1") == 0,
          "unlocked student can login and failures cleared");
    check(sys.login(Role::Teacher, "T102", "wrong123") == nullptr &&
              sys.login(Role::Teacher, "T102", "wrong123") == nullptr &&
              sys.login(Role::Teacher, "T102", "wrong123") == nullptr &&
              sys.login(Role::Teacher, "T102", "wrong123") == nullptr,
          "teacher wrong attempts do not lock");
    check(!sys.is_locked(Role::Teacher, "T102") &&
              sys.failed_login_attempts(Role::Teacher, "T102") == 0 &&
              sys.login(Role::Teacher, "T102", "Teacher123") != nullptr,
          "teacher can always login");
    check(sys.login(Role::Admin, "admin", "wrong123") == nullptr &&
              sys.login(Role::Admin, "admin", "wrong123") == nullptr &&
              sys.login(Role::Admin, "admin", "wrong123") == nullptr &&
              sys.login(Role::Admin, "admin", "wrong123") == nullptr,
          "admin wrong attempts do not lock");
    check(!sys.is_locked(Role::Admin, "admin") &&
              sys.failed_login_attempts(Role::Admin, "admin") == 0 &&
              sys.login(Role::Admin, "admin", "admin123") != nullptr,
          "admin can always login");

    // ---------------- 收尾 ----------------
    if (g_fail == 0) fs::remove_all(base, ec);
    else std::cout << "\n(kept test directory: " << base << ")\n";

    std::cout << "\n==== extra_selftest: PASS=" << g_pass
              << " FAIL=" << g_fail << " ====\n";
    return g_fail == 0 ? 0 : 1;
}
