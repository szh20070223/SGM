#ifndef EXTRA_IMPORT_EXPORT_H
#define EXTRA_IMPORT_EXPORT_H
// ============================================================
//  import_export.h —— 管理员端导入 / 导出与报表文本（C · 扩展层）
//
//  和 A 的 persistence.cpp 的分工：
//    persistence.cpp  → 系统自己的 JSON 存档（data/*.json）
//    import_export.cpp→ 对外的 TXT / CSV：解析（导入）与生成（导出/屏幕）
//
//  依赖方向：
//    本模块只调用 GradeSystem 的公有方法，不碰私有成员，不改 A 的文件；
//    排名 / 统计 / 班级显示复用 B 的 RankManager / StatsManager / biz_common。
//
//  导入文件格式（UTF-8，表头可有可无，以 # 开头的行为注释）：
//    学生：3 列 学号,姓名,班级
//          6 列 学号,姓名,性别,年级,班级,电话
//          7 列 学号,姓名,性别,年级,班级,电话,初始密码
//          初始密码留空时使用 DataImporter::default_student_password()
//    成绩：5 列 学号,考试名称,考试日期,科目,成绩
//          4 列 学号,考试名称,科目,成绩（日期留空 = 当天）
//
//  导出统一写到 exports/{students,scores,rankings,stats,logs,templates}/，
//  文件名带时间戳，UTF-8 带 BOM（Windows 记事本/Excel 打开中文不乱码）。
// ============================================================

#include <cstddef>
#include <string>
#include <vector>

#include "GradeSystem.h"
#include "model.h"

namespace extra {

// ---- 导入结果 ----
struct ImportIssue {
    std::size_t line = 0;    // 文件物理行号（从 1 开始）；0 表示不是某一行的问题
    std::string message;
};

struct ImportReport {
    std::string path;
    std::size_t data_rows = 0;     // 数据行数（不含表头/空行/注释）
    std::size_t imported = 0;      // 真正写入系统的行数
    std::size_t bad_rows = 0;      // 有问题的数据行数（按行去重）
    std::size_t skipped_lines = 0; // 表头 / 空行 / 注释
    bool file_ok = true;           // 文件能否打开
    bool aborted = false;          // 全或无模式下因检查失败中止
    std::string error;             // 文件级错误
    std::vector<ImportIssue> issues;

    // 全部数据行都成功写入才算 true。
    bool ok() const;
    // 一句话摘要 + 逐行错误（可直接打印）。
    std::string summary() const;
};

enum class RankingKind { Total, Average, Subject };

struct ExportResult {
    bool ok = false;
    std::string path;
    std::string error;
};

// ---------------------------------------------------------------------------
// 导入器：读文件 → 逐行校验 / 报行号 → 调 A 的 import_*_batch（整批只落盘一次）
// ---------------------------------------------------------------------------
class DataImporter {
public:
    ImportReport import_students(GradeSystem& sys, const std::string& path,
                                 bool skip_bad) const;
    ImportReport import_teachers(GradeSystem& sys, const std::string& path,
                                 bool skip_bad) const;
    ImportReport import_scores(GradeSystem& sys, const std::string& path,
                               bool skip_bad) const;

    // 学生导入时初始密码留空使用的默认密码（也写在模板注释里）。
    static const char* default_student_password();
    // 教师导入时初始密码留空使用的默认密码。
    static const char* default_teacher_password();
};

// ---------------------------------------------------------------------------
// 导出器：报告文本（屏幕与文件共用） + 写文件
// ---------------------------------------------------------------------------
class DataExporter {
public:
    explicit DataExporter(std::string export_root = "exports");

    const std::string& export_root() const { return export_root_; }
    void set_export_root(const std::string& dir) { export_root_ = dir; }

    // ---- 报告文本：屏幕显示和导出文件都调用同一份，保证数字一致 ----
    // class_id 为空表示全校；exam_name 为空时按"无考试数据"处理。
    static std::string student_list_report(const GradeSystem& sys,
                                           const std::string& class_id);
    static std::string score_sheet_report(const GradeSystem& sys,
                                          const std::string& class_id,
                                          const std::string& exam_name);
    static std::string ranking_report(const GradeSystem& sys,
                                      const std::string& class_id,
                                      const std::string& exam_name,
                                      RankingKind kind,
                                      const std::string& subject,
                                      bool descend);
    static std::string statistics_report(const GradeSystem& sys,
                                         const std::string& class_id,
                                         const std::string& exam_name);
    static std::string log_report(const std::vector<log_entry>& entries,
                                  const std::string& title);

    // ---- 写文件 ----
    ExportResult export_students(const GradeSystem& sys,
                                 const std::string& class_id) const;
    ExportResult export_scores(const GradeSystem& sys,
                               const std::string& class_id,
                               const std::string& exam_name) const;
    ExportResult export_ranking(const GradeSystem& sys,
                                const std::string& class_id,
                                const std::string& exam_name,
                                RankingKind kind,
                                const std::string& subject,
                                bool descend) const;
    ExportResult export_statistics(const GradeSystem& sys,
                                   const std::string& class_id,
                                   const std::string& exam_name) const;
    ExportResult export_logs(const std::vector<log_entry>& entries,
                             const std::string& title) const;

    // ---- 生成导入模板（只有表头 + 注释，不写示例数据，避免误导入） ----
    ExportResult write_student_template() const;
    ExportResult write_teacher_template() const;
    ExportResult write_score_template() const;

private:
    ExportResult write_text(const std::string& category,
                            const std::string& base,
                            const std::string& content,
                            const std::string& extension) const;

    std::string export_root_;
};

} // namespace extra

#endif // EXTRA_IMPORT_EXPORT_H
