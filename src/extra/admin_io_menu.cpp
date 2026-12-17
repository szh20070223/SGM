// ============================================================
//  admin_io_menu.cpp —— 管理员端的导入导出 / 统计可视化 / 日志 / 备份（C 负责）
// ============================================================
#include "admin_menu.h"

#include <algorithm>
#include <array>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

#include "biz_common.h"
#include "extra/core_compat.h"
#include "extra/log_center.h"
#include "ranking.h"
#include "stats.h"
#include "ui.h"

namespace extra {

// ============================================================
//  一级菜单：导入导出 / 统计 / 日志 / 备份
// ============================================================
void AdminMenu::menu_import_export() {
    while (true) {
        hr();
        std::cout << "【批量导入 / 导出】\n";
        hr();
        std::cout << "  1. 导入学生（TXT/CSV）\n"
                     "  2. 导入教师（TXT/CSV）\n"
                     "  3. 导入成绩（TXT/CSV）\n"
                     "  4. 导出学生信息（TXT）\n"
                     "  5. 导出成绩单（TXT）\n"
                     "  6. 导出排名表（TXT）\n"
                     "  7. 导出统计报表（TXT）\n"
                     "  8. 导出操作日志（TXT）\n"
                     "  9. 生成导入模板（CSV）\n"
                     "  0. 返回\n";
        int choice = 0;
        if (!::ask_int("请选择: ", choice)) return;
        switch (choice) {
            case 1: import_students_flow(); break;
            case 2: import_teachers_flow(); break;
            case 3: import_scores_flow(); break;
            case 4: export_students_flow(); break;
            case 5: export_scores_flow(); break;
            case 6: export_ranking_flow(); break;
            case 7: export_statistics_flow(); break;
            case 8: export_logs_flow(); break;
            case 9: generate_templates_flow(); break;
            case 0: return;
            default: std::cout << "  ! 没有这个选项。\n"; break;
        }
    }
}

void AdminMenu::menu_stats() {
    while (true) {
        hr();
        std::cout << "【统计与可视化】\n";
        hr();
        std::cout << "  1. 成绩统计 + 柱状图 / 饼图 / 直方图\n"
                     "  2. 导出统计报表（TXT）\n"
                     "  0. 返回\n";
        int choice = 0;
        if (!::ask_int("请选择: ", choice)) return;
        switch (choice) {
            case 1: show_stats_visual(); break;
            case 2: export_statistics_flow(); break;
            case 0: return;
            default: std::cout << "  ! 没有这个选项。\n"; break;
        }
    }
}

void AdminMenu::menu_logs() {
    while (true) {
        hr();
        std::cout << "【操作日志】共 " << sys_.logs().size() << " 条\n";
        hr();
        std::cout << "  1. 查看最近 N 条\n"
                     "  2. 条件检索（关键字 / 账号 / 时间）\n"
                     "  3. 导出日志（全部或按条件）\n"
                     "  4. 清空日志（需要 core 接口）\n"
                     "  0. 返回\n";
        int choice = 0;
        if (!::ask_int("请选择: ", choice)) return;
        switch (choice) {
            case 1: view_recent_logs(); break;
            case 2: search_logs(); break;
            case 3: export_logs_flow(); break;
            case 4: clear_logs_flow(); break;
            case 0: return;
            default: std::cout << "  ! 没有这个选项。\n"; break;
        }
    }
}

void AdminMenu::menu_backup() {
    while (true) {
        hr();
        std::cout << "【数据备份与恢复】\n";
        hr();
        std::cout << "  1. 创建备份\n"
                     "  2. 查看备份列表\n"
                     "  3. 恢复备份\n"
                     "  0. 返回\n";
        int choice = 0;
        if (!::ask_int("请选择: ", choice)) return;
        switch (choice) {
            case 1: create_backup_flow(); break;
            case 2: list_backups_flow(); break;
            case 3: restore_backup_flow(); break;
            case 0: return;
            default: std::cout << "  ! 没有这个选项。\n"; break;
        }
        if (exit_requested_) return;
    }
}

// ============================================================
//  导入
// ============================================================
void AdminMenu::import_students_flow() {
    hr();
    std::cout << "【导入学生】\n";
    std::cout << "  文件格式：UTF-8 TXT/CSV；3 列（学号,姓名,班级）、\n"
                 "  6 列（学号,姓名,性别,年级,班级,电话）或 7 列（最后一列为初始密码）。\n"
                 "  表头可有可无，以 # 开头的行是注释；初始密码留空时使用 "
              << DataImporter::default_student_password() << "。\n"
              << "  顺序要求：班级 → 学生 → 成绩；班级不存在的学生行会被拒绝。\n";

    std::string path;
    if (!ask_text("学生文件路径（可直接把文件拖入窗口；直接回车取消）: ",
                  path, false))
        return;
    const bool skip_bad =
        ::ask_yes_no("是否跳过坏行，继续导入好行？", false);

    const ImportReport report = importer_.import_students(sys_, path, skip_bad);
    std::cout << "\n" << report.summary() << "\n";
    if (report.imported > 0) {
        audit_and_save("import_students",
                       "导入学生：" + report.path + "，成功导入 " +
                           std::to_string(report.imported) + " 行");
    }
    ::pause();
}

void AdminMenu::import_teachers_flow() {
    hr();
    std::cout << "【导入教师】\n";
    std::cout << "  文件格式：UTF-8 TXT/CSV；3 列（工号,姓名,初始密码）、\n"
                 "  4 列（再加任教科目）或 5 列（再加任教班级，填班级编号）。\n"
                 "  任教科目 / 任教班级有多个时用 / 分隔（如 语文/数学、C1/C2）。\n"
                 "  初始密码留空时使用 "
              << DataImporter::default_teacher_password()
              << "；任教班级必须已经存在。\n";

    std::string path;
    if (!ask_text("教师文件路径（可直接把文件拖入窗口；直接回车取消）: ",
                  path, false))
        return;
    const bool skip_bad =
        ::ask_yes_no("是否跳过坏行，继续导入好行？", false);

    const ImportReport report = importer_.import_teachers(sys_, path, skip_bad);
    std::cout << "\n" << report.summary() << "\n";
    if (report.imported > 0) {
        audit_and_save("import_teachers",
                       "导入教师：" + report.path + "，成功导入 " +
                           std::to_string(report.imported) + " 行");
    }
    ::pause();
}

void AdminMenu::import_scores_flow() {
    hr();
    std::cout << "【导入成绩】\n";
    std::cout << "  文件格式：UTF-8 TXT/CSV；5 列（学号,考试名称,考试日期,科目,成绩），\n"
                 "  或 4 列（学号,考试名称,科目,成绩，日期留空=当天）。\n"
                 "  学号必须已经存在；同一文件内（学号,考试,科目）不能重复。\n";

    std::string path;
    if (!ask_text("成绩文件路径（可直接把文件拖入窗口；直接回车取消）: ",
                  path, false))
        return;
    const bool skip_bad =
        ::ask_yes_no("是否跳过坏行，继续导入好行？", false);

    const ImportReport report = importer_.import_scores(sys_, path, skip_bad);
    std::cout << "\n" << report.summary() << "\n";
    if (report.imported > 0) {
        audit_and_save("import_scores",
                       "导入成绩：" + report.path + "，成功导入 " +
                           std::to_string(report.imported) + " 行");
    }
    ::pause();
}

// ============================================================
//  导出
// ============================================================
void AdminMenu::export_students_flow() {
    const ClassChoice choice = choose_class(true, false);
    if (choice.cancelled) return;

    const ExportResult result =
        exporter_.export_students(sys_, choice.class_id);
    if (!result.ok) {
        std::cout << "  ! 导出失败：" << result.error << "\n";
        ::pause();
        return;
    }
    std::cout << "  √ 已导出学生信息：\n    " << result.path << "\n";
    audit_and_save("export_students", "导出学生信息：" + result.path);
    ::pause();
}

void AdminMenu::export_scores_flow() {
    const ClassChoice choice = choose_class(true, false);
    if (choice.cancelled) return;
    const std::vector<Student*> students =
        students_in_class(sys_, choice.class_id);
    if (students.empty()) {
        std::cout << "该范围内还没有学生。\n";
        ::pause();
        return;
    }
    const std::string exam = choose_exam(students, false);
    if (exam.empty()) return;

    const ExportResult result =
        exporter_.export_scores(sys_, choice.class_id, exam);
    if (!result.ok) {
        std::cout << "  ! 导出失败：" << result.error << "\n";
        ::pause();
        return;
    }
    std::cout << "  √ 已导出成绩单：\n    " << result.path << "\n";
    audit_and_save("export_scores", "导出成绩单：" + result.path);
    ::pause();
}

void AdminMenu::export_ranking_flow() {
    const ClassChoice choice = choose_class(true, false);
    if (choice.cancelled) return;
    const std::vector<Student*> students =
        students_in_class(sys_, choice.class_id);
    if (students.empty()) {
        std::cout << "该范围内还没有学生。\n";
        ::pause();
        return;
    }
    const std::string exam = choose_exam(students, false);
    if (exam.empty()) return;

    const std::vector<std::string> subjects = subjects_in_exam(students, exam);
    std::vector<std::string> kinds = {"按总分", "按平均分"};
    for (const std::string& subject : subjects)
        kinds.push_back("按单科：" + subject);
    const int k = ::choose_from("选择排名方式：", kinds);
    if (k == 0) return;

    RankingKind kind = RankingKind::Total;
    std::string subject;
    if (k == 2) {
        kind = RankingKind::Average;
    } else if (k >= 3) {
        kind = RankingKind::Subject;
        subject = subjects[static_cast<std::size_t>(k) - 3];
    }

    const int dir = ::choose_from(
        "选择排序方向：", {"降序（分数从高到低）", "升序（分数从低到高）"});
    if (dir == 0) return;
    const bool descend = (dir == 1);

    const ExportResult result = exporter_.export_ranking(
        sys_, choice.class_id, exam, kind, subject, descend);
    if (!result.ok) {
        std::cout << "  ! 导出失败：" << result.error << "\n";
        ::pause();
        return;
    }
    std::cout << "  √ 已导出排名表：\n    " << result.path << "\n";
    audit_and_save("export_ranking", "导出排名表：" + result.path);
    ::pause();
}

void AdminMenu::export_statistics_flow() {
    const ClassChoice choice = choose_class(true, false);
    if (choice.cancelled) return;
    const std::vector<Student*> students =
        students_in_class(sys_, choice.class_id);
    if (students.empty()) {
        std::cout << "该范围内还没有学生。\n";
        ::pause();
        return;
    }
    const std::string exam = choose_exam(students, false);
    if (exam.empty()) return;

    const ExportResult result =
        exporter_.export_statistics(sys_, choice.class_id, exam);
    if (!result.ok) {
        std::cout << "  ! 导出失败：" << result.error << "\n";
        ::pause();
        return;
    }
    std::cout << "  √ 已导出统计报表：\n    " << result.path << "\n";
    audit_and_save("export_statistics", "导出统计报表：" + result.path);
    ::pause();
}

void AdminMenu::export_logs_flow() {
    const int mode = ::choose_from(
        "导出范围：", {"导出全部日志", "按条件筛选后导出"});
    if (mode == 0) return;

    LogFilter filter;
    if (mode == 2 && !prompt_log_filter(filter)) return;

    const std::vector<log_entry> entries =
        filter.empty() ? sys_.recent_logs(0)
                       : LogCenter::filter(sys_.recent_logs(0), filter);
    if (entries.empty()) {
        std::cout << "没有符合条件的日志。\n";
        ::pause();
        return;
    }

    const std::string title = LogCenter::description(filter);
    const ExportResult result = exporter_.export_logs(entries, title);
    if (!result.ok) {
        std::cout << "  ! 导出失败：" << result.error << "\n";
        ::pause();
        return;
    }
    std::cout << "  √ 已导出 " << entries.size() << " 条操作日志：\n    "
              << result.path << "\n";
    audit_and_save("export_logs", "导出操作日志：" + result.path);
    ::pause();
}

void AdminMenu::generate_templates_flow() {
    const ExportResult student = exporter_.write_student_template();
    const ExportResult teacher = exporter_.write_teacher_template();
    const ExportResult score = exporter_.write_score_template();

    if (student.ok)
        std::cout << "  √ 学生导入模板：\n    " << student.path << "\n";
    else
        std::cout << "  ! 学生导入模板生成失败：" << student.error << "\n";
    if (teacher.ok)
        std::cout << "  √ 教师导入模板：\n    " << teacher.path << "\n";
    else
        std::cout << "  ! 教师导入模板生成失败：" << teacher.error << "\n";
    if (score.ok)
        std::cout << "  √ 成绩导入模板：\n    " << score.path << "\n";
    else
        std::cout << "  ! 成绩导入模板生成失败：" << score.error << "\n";
    ::pause();
}

// ============================================================
//  统计与可视化
// ============================================================
void AdminMenu::show_stats_visual() {
    const ClassChoice choice = choose_class(true, false);
    if (choice.cancelled) return;
    const std::vector<Student*> students =
        students_in_class(sys_, choice.class_id);
    if (students.empty()) {
        std::cout << "该范围内还没有学生。\n";
        ::pause();
        return;
    }
    const std::string exam = choose_exam(students, false);
    if (exam.empty()) return;

    std::cout << "\n" << DataExporter::statistics_report(sys_, choice.class_id, exam);

    StatsManager manager;
    const StatsReport report = manager.compute(students, exam);
    if (report.student_count == 0 || report.subjects.empty()) {
        ::pause();
        return;
    }

    std::vector<std::pair<std::string, double>> mean_items;
    for (const SubjectStats& s : report.subjects)
        mean_items.emplace_back(s.subject, s.mean);
    std::cout << visualizer_.bar_chart(mean_items, "各科平均分（柱状图）");

    std::vector<double> all_scores;
    int bands[5] = {0, 0, 0, 0, 0};
    for (const Student* s : students) {
        const exam_record* record = find_exam(*s, exam);
        if (record == nullptr) continue;
        for (const grade_ele& g : record->grades) {
            all_scores.push_back(g.score);
            if (g.score >= 90.0) ++bands[0];
            else if (g.score >= 80.0) ++bands[1];
            else if (g.score >= 70.0) ++bands[2];
            else if (g.score >= 60.0) ++bands[3];
            else ++bands[4];
        }
    }

    const std::vector<std::pair<std::string, double>> band_items = {
        {"优秀（90-100）", static_cast<double>(bands[0])},
        {"良好（80-89）", static_cast<double>(bands[1])},
        {"中等（70-79）", static_cast<double>(bands[2])},
        {"及格（60-69）", static_cast<double>(bands[3])},
        {"不及格（<60）", static_cast<double>(bands[4])}};
    std::cout << visualizer_.pie_chart(band_items, "成绩等级分布（饼图）");
    std::cout << visualizer_.histogram(all_scores, 10, "成绩分布直方图");
    ::pause();
}

// ============================================================
//  日志
// ============================================================
void AdminMenu::view_recent_logs() {
    int n = 0;
    while (true) {
        if (!::ask_int("查看最近多少条？（1~2000，0=全部）: ", n)) return;
        if (n >= 0 && n <= 2000) break;
        std::cout << "  ! 请输入 0~2000。\n";
    }

    const std::vector<log_entry> entries =
        sys_.recent_logs(static_cast<std::size_t>(n));
    const std::string title =
        (n == 0) ? "全部日志" : "最近 " + std::to_string(n) + " 条";
    std::cout << "\n" << exporter_.log_report(entries, title);
    ::pause();
}

void AdminMenu::search_logs() {
    LogFilter filter;
    if (!prompt_log_filter(filter)) return;
    const std::vector<log_entry> entries =
        LogCenter::filter(sys_.recent_logs(0), filter);
    std::cout << "\n"
              << exporter_.log_report(entries, LogCenter::description(filter));
    ::pause();
}

void AdminMenu::clear_logs_flow() {
    if (!core_compat::has_clear_logs<GradeSystem>::value) {
        print_missing_interface("清空日志", "bool clear_logs();");
        ::pause();
        return;
    }
    if (!::ask_yes_no(
            "确定清空全部操作日志？清空后会保留一条本次清空操作的记录，"
            "此操作不可恢复。",
            false)) {
        std::cout << "已取消。\n";
        ::pause();
        return;
    }

    bool supported = false;
    if (!core_compat::call_clear_logs(sys_, supported) || !supported) {
        if (!supported)
            print_missing_interface("清空日志", "bool clear_logs();");
        else
            std::cout << "  ! 清空日志失败。\n";
        ::pause();
        return;
    }
    if (audit_and_save("clear_logs", "清空全部操作日志（保留本条记录）"))
        std::cout << "  √ 已清空操作日志，并保留了清空记录。\n";
    ::pause();
}

// ============================================================
//  备份与恢复
// ============================================================
void AdminMenu::create_backup_flow() {
    std::string error;
    const std::string path = backup_.create_backup(sys_, error);
    if (path.empty()) {
        std::cout << "  ! 备份失败：" << error << "\n";
        ::pause();
        return;
    }
    std::cout << "  √ 已创建备份：\n    " << path << "\n";
    audit_and_save("backup_data", "创建备份：" + path);
    ::pause();
}

void AdminMenu::list_backups_flow() {
    const std::vector<BackupInfo> backups = backup_.list_backups();
    if (backups.empty()) {
        std::cout << "\n还没有备份。\n";
        ::pause();
        return;
    }

    std::cout << "\n==================== 备份列表 ====================\n";
    std::cout << pad_right("备份名称", 42) << pad_left("JSON 文件数", 12)
              << pad_left("大小(bytes)", 14) << "\n";
    for (const BackupInfo& b : backups) {
        std::cout << pad_right(b.name, 42)
                  << pad_left(std::to_string(b.json_files), 12)
                  << pad_left(std::to_string(b.bytes), 14) << "\n";
    }
    std::cout << "共 " << backups.size() << " 个备份\n";
    ::pause();
}

void AdminMenu::restore_backup_flow() {
    const std::vector<BackupInfo> backups = backup_.list_backups();
    if (backups.empty()) {
        std::cout << "\n还没有备份，无法恢复。\n";
        ::pause();
        return;
    }

    std::vector<std::string> labels;
    for (const BackupInfo& b : backups)
        labels.push_back(b.name + "（" + std::to_string(b.json_files) +
                         " 个 JSON 文件）");
    const int k = ::choose_from("选择要恢复的备份：", labels);
    if (k == 0) return;
    const BackupInfo& chosen = backups[static_cast<std::size_t>(k) - 1];

    if (!::ask_yes_no("确定从备份 " + chosen.name +
                          " 恢复？当前 data/ 下所有 JSON 文件将被覆盖，"
                          "恢复后会重新加载数据。",
                      false)) {
        std::cout << "已取消。\n";
        ::pause();
        return;
    }

    std::string safety_error;
    const std::string safety_path =
        backup_.create_backup(sys_, safety_error, "pre_restore");
    if (safety_path.empty()) {
        std::cout << "  ! 恢复前自动安全备份失败，已中止恢复："
                  << safety_error << "\n";
        ::pause();
        return;
    }
    std::cout << "已自动备份当前数据到：\n    " << safety_path << "\n";

    std::string error;
    if (!backup_.restore_backup(sys_, chosen.path, error)) {
        std::cout << "  ! 恢复失败：" << error << "\n"
                  << "    当前会话可能已失效，请重新登录后再操作。\n"
                  << "    恢复前安全备份：" << safety_path << "\n";
        exit_requested_ = true;
        ::pause();
        return;
    }

    // sys.load() 会销毁原来的 Admin 对象；此后只能使用 admin_id_ 字符串，
    // 不能再访问 run_admin_menu 参数里的 Admin& 引用。
    audit_and_save("restore_data",
                   "从备份恢复：" + chosen.name + "（恢复前已自动备份到 " +
                       safety_path + "）");
    if (!admin_still_present()) {
        std::cout << "  √ 数据已从备份恢复，但恢复后的数据里没有当前管理员"
                     "账号（或该账号已被禁用）。\n"
                  << "    即将退出管理员菜单，请重新登录。\n";
        exit_requested_ = true;
    } else {
        std::cout << "  √ 已从备份 " << chosen.name
                  << " 恢复数据并重新加载。\n";
    }
    ::pause();
}

} // namespace extra
