#ifndef EXTRA_ADMIN_MENU_INTERNAL_H
#define EXTRA_ADMIN_MENU_INTERNAL_H
// ============================================================
//  admin_menu.h —— 管理员菜单的内部类声明（C · 扩展层）
//
//  对外仍然只暴露 include/menus.h 里的 run_admin_menu()，与 B 的
//  StudentMenu / TeacherMenu 保持一致；本头文件只给 src/extra 内的
//  实现文件使用。
// ============================================================

#include <string>
#include <vector>

#include "GradeSystem.h"
#include "extra/backup.h"
#include "extra/import_export.h"
#include "extra/log_center.h"
#include "extra/visualize.h"
#include "menu.h"
#include "model.h"

namespace extra {

// 选班级的结果：
//   all      = 选择"全校"（仅统计/导出类功能允许）
//   unassign = 选择"取消分班"
struct ClassChoice {
    bool cancelled = true;
    bool all = false;
    bool unassign = false;
    std::string class_id;
};

class AdminMenu : public Menu {
public:
    AdminMenu(GradeSystem& sys, std::string admin_id);

    void show() override;
    std::string title() const override { return "管理员菜单"; }

private:
    // ---------------- 公共辅助 ----------------
    static std::string trim_copy(const std::string& text);
    static std::string lower_ascii(const std::string& text);
    static bool is_valid_id(const std::string& id);
    static bool contains_ci(const std::string& text, const std::string& key);
    static std::string role_label(Role role);
    static std::vector<std::string> split_tokens(const std::string& text);
    static std::string join_list(const std::vector<std::string>& items,
                                 const std::string& separator);
    static bool field_fits(const std::string& text);
    static void print_missing_interface(const std::string& feature,
                                        const std::string& signature);

    bool ask_text(const std::string& prompt, std::string& out, bool allow_empty);
    bool ask_text_keep(const std::string& prompt, const std::string& current,
                       bool allow_clear, std::string& out);
    bool ask_new_password(std::string& out);
    bool choose_role(Role& out);

    ClassChoice choose_class(bool allow_all, bool allow_unassign);
    std::string choose_exam(const std::vector<Student*>& students, bool allow_new);
    std::string choose_subject(const std::vector<Student*>& students,
                               const std::string& exam_name);
    Student* pick_student();
    Teacher* pick_teacher();
    Admin* pick_admin();
    bool load_admin_list(std::vector<Admin*>& admins, bool print_missing);
    std::vector<std::string> read_id_list(const std::string& what);
    bool prompt_log_filter(LogFilter& filter);
    User* find_account(Role role, const std::string& id);
    std::string current_admin_name();
    bool admin_still_present();
    void append_audit(const std::string& action, const std::string& detail);
    bool audit_and_save(const std::string& action, const std::string& detail);
    void reset_account_password(Role role, const std::string& id,
                                const std::string& account_label);

    // 学生 / 教师账号共用的批量操作
    void delete_accounts_flow(Role role);
    void set_accounts_disabled_flow(Role role);

    // ---------------- 一级菜单 ----------------
    void menu_students();
    void menu_teachers();
    void menu_admins();
    void menu_classes();
    void menu_subjects();
    void menu_scores();
    void menu_import_export();
    void menu_stats();
    void menu_logs();
    void menu_backup();
    void menu_security();

    // ---------------- 学生账号 ----------------
    void list_students();
    void create_student();
    void batch_create_students();
    void reset_student_password();
    void assign_student_class();
    void edit_student_profile();

    // ---------------- 教师账号 ----------------
    void list_teachers();
    void create_teacher();
    void batch_create_teachers();
    void edit_teacher_profile();
    void set_teacher_subjects();
    void add_teacher_class();
    void remove_teacher_class();
    void reset_teacher_password();

    // ---------------- 管理员账号 ----------------
    void list_admins();
    void create_admin();
    void delete_admin();

    // ---------------- 班级 / 科目 ----------------
    void list_classes();
    void create_class();
    void edit_class();
    void delete_class();
    void assign_head_teacher();

    void list_subjects();
    void create_subject();
    void delete_subject();
    void rename_subject();

    // ---------------- 成绩 ----------------
    void query_student_scores();
    void query_class_scores();
    void record_score();

    // ---------------- 导入导出 ----------------
    void import_students_flow();
    void import_teachers_flow();
    void import_scores_flow();
    void export_students_flow();
    void export_scores_flow();
    void export_ranking_flow();
    void export_statistics_flow();
    void export_logs_flow();
    void generate_templates_flow();

    // ---------------- 统计 / 日志 / 备份 / 安全 ----------------
    void show_stats_visual();
    void view_recent_logs();
    void search_logs();
    void clear_logs_flow();
    void create_backup_flow();
    void list_backups_flow();
    void restore_backup_flow();

    void unlock_account_flow();
    void reset_one_password_flow();
    void batch_reset_passwords_flow();

    // ---------------- 成员 ----------------
    GradeSystem& sys_;
    std::string admin_id_;
    DataImporter importer_;
    DataExporter exporter_;
    Visualizer visualizer_;
    BackupManager backup_;
    bool exit_requested_ = false;
};

} // namespace extra

#endif // EXTRA_ADMIN_MENU_INTERNAL_H
