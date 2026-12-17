#ifndef UI_TABS_H
#define UI_TABS_H

#include <QWidget>

#include <string>
#include <vector>

#include "GradeSystem.h"
#include "ui_common.h"

class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QTabWidget;
class BarChartWidget;
class PieChartWidget;

// ============================================================
//  排名页：学生 / 教师共用（排名算法直接调 B 的 RankManager）
// ============================================================
class RankingTab : public RefreshableTab {
public:
    // teacher_mode=true 时带"班级"下拉框（teacher 不能为空）；
    // teacher_mode=false 时看 highlight 所在班（没有班级则看全校）
    RankingTab(GradeSystem& sys, bool teacher_mode, const Teacher* teacher,
               Student* highlight, QWidget* parent = nullptr);
    void refresh() override;

private:
    std::vector<Student*> scope_students();
    void reload_exams();
    void reload_subjects();
    void recompute();

    GradeSystem& sys_;
    bool teacher_mode_;
    const Teacher* teacher_;
    Student* highlight_;
    QComboBox* class_combo_ = nullptr;
    QComboBox* exam_combo_ = nullptr;
    QComboBox* mode_combo_ = nullptr;    // 总分 / 平均分 / 单科
    QComboBox* subject_combo_ = nullptr;
    QComboBox* order_combo_ = nullptr;   // 降序 / 升序
    QTableWidget* table_ = nullptr;
    QLabel* info_ = nullptr;
};

// 修改密码（学生 / 教师共用）
class ChangePasswordTab : public RefreshableTab {
public:
    ChangePasswordTab(GradeSystem& sys, Role role, const std::string& user_id,
                      QWidget* parent = nullptr);
    void refresh() override {}
private:
    GradeSystem& sys_;
    Role role_;
    std::string user_id_;
    QLineEdit* old_ = nullptr;
    QLineEdit* first_ = nullptr;
    QLineEdit* second_ = nullptr;
    QLabel* message_ = nullptr;
};

// ============================================================
//  学生端
// ============================================================
class StudentInfoTab : public RefreshableTab {
public:
    StudentInfoTab(GradeSystem& sys, const std::string& stu_id, QWidget* parent = nullptr);
    void refresh() override;
private:
    GradeSystem& sys_;
    std::string stu_id_;
    QLabel* value_[8] = {};
};

class StudentScoresTab : public RefreshableTab {
public:
    StudentScoresTab(GradeSystem& sys, const std::string& stu_id, QWidget* parent = nullptr);
    void refresh() override;
private:
    void recompute();
    GradeSystem& sys_;
    std::string stu_id_;
    QComboBox* exam_combo_ = nullptr;
    QTableWidget* table_ = nullptr;
    QLabel* summary_ = nullptr;
};

class StudentLoginTab : public RefreshableTab {
public:
    StudentLoginTab(GradeSystem& sys, const std::string& stu_id, QWidget* parent = nullptr);
    void refresh() override;
private:
    GradeSystem& sys_;
    std::string stu_id_;
    QListWidget* list_ = nullptr;
};

class StudentExportTab : public RefreshableTab {
public:
    StudentExportTab(GradeSystem& sys, const std::string& stu_id, QWidget* parent = nullptr);
    void refresh() override;
private:
    GradeSystem& sys_;
    std::string stu_id_;
    QComboBox* exam_combo_ = nullptr;
    QComboBox* subject_combo_ = nullptr;
    QLabel* result_ = nullptr;
};

// ============================================================
//  教师端
// ============================================================
class TeacherClassesTab : public RefreshableTab {
public:
    TeacherClassesTab(GradeSystem& sys, const std::string& teacher_id,
                      QWidget* parent = nullptr);
    void refresh() override;
private:
    void reload();
    GradeSystem& sys_;
    std::string teacher_id_;
    QComboBox* class_combo_ = nullptr;
    QTableWidget* table_ = nullptr;
};

class TeacherSearchTab : public RefreshableTab {
public:
    TeacherSearchTab(GradeSystem& sys, const std::string& teacher_id,
                     QWidget* parent = nullptr);
    void refresh() override;
private:
    void search();
    void load_selected();
    void save();
    GradeSystem& sys_;
    std::string teacher_id_;
    QComboBox* class_combo_ = nullptr;
    QLineEdit* keyword_ = nullptr;
    QTableWidget* table_ = nullptr;
    QLineEdit* name_ = nullptr;
    QLineEdit* gender_ = nullptr;
    QLineEdit* grade_ = nullptr;
    QLineEdit* phone_ = nullptr;
    QLabel* message_ = nullptr;
    std::vector<std::string> matched_ids_;
};

class TeacherScoreTab : public RefreshableTab {
public:
    TeacherScoreTab(GradeSystem& sys, const std::string& teacher_id,
                    QWidget* parent = nullptr);
    void refresh() override;
private:
    void reload_students();
    void reload_choices();
    void save();
    GradeSystem& sys_;
    std::string teacher_id_;
    QComboBox* class_combo_ = nullptr;
    QComboBox* stu_combo_ = nullptr;
    QComboBox* exam_combo_ = nullptr;
    QComboBox* subject_combo_ = nullptr;
    QDoubleSpinBox* score_ = nullptr;
    QLabel* message_ = nullptr;
};

class TeacherStatsTab : public RefreshableTab {
public:
    TeacherStatsTab(GradeSystem& sys, const std::string& teacher_id,
                    QWidget* parent = nullptr);
    void refresh() override;
private:
    void reload_exams();
    void recompute();
    GradeSystem& sys_;
    std::string teacher_id_;
    QComboBox* class_combo_ = nullptr;
    QComboBox* exam_combo_ = nullptr;
    QTableWidget* table_ = nullptr;
    QLabel* info_ = nullptr;
};

class TeacherExportTab : public RefreshableTab {
public:
    TeacherExportTab(GradeSystem& sys, const std::string& teacher_id,
                     QWidget* parent = nullptr);
    void refresh() override;
private:
    void reload_exams();
    void do_export();
    void export_extra(int kind);
    GradeSystem& sys_;
    std::string teacher_id_;
    QComboBox* class_combo_ = nullptr;
    QComboBox* exam_combo_ = nullptr;
    QLabel* result_ = nullptr;
};

// ============================================================
//  成绩可视化（教师 / 管理员共用；学生端不挂载）
//  admin_mode=true：可选"全校"或任意班级；teacher 模式只能选自己的班
// ============================================================
class ScoreChartTab : public RefreshableTab {
public:
    ScoreChartTab(GradeSystem& sys, const std::string& teacher_id, bool admin_mode,
                  QWidget* parent = nullptr);
    void refresh() override;
private:
    void reload_exams();
    void reload_subjects();
    void recompute();
    GradeSystem& sys_;
    std::string teacher_id_;
    bool admin_mode_;
    QComboBox* class_combo_ = nullptr;
    QComboBox* exam_combo_ = nullptr;
    QComboBox* subject_combo_ = nullptr;
    QLabel* summary_ = nullptr;
    BarChartWidget* bar_ = nullptr;
    PieChartWidget* pie_ = nullptr;
    BarChartWidget* hist_ = nullptr;
};

// ============================================================
//  管理员端
// ============================================================
class AdminAccountsTab : public RefreshableTab {
public:
    AdminAccountsTab(GradeSystem& sys, const std::string& admin_id,
                     QWidget* parent = nullptr);
    void refresh() override;
private:
    void reload_students();
    void reload_teachers();
    void reload_admins();
    void add_student();
    void edit_student();
    void move_student();
    void remove_student();
    void add_teacher();
    void edit_teacher();
    void set_teacher_subjects();
    void set_teacher_classes();
    void remove_teacher();
    void add_admin();
    void remove_admin();
    void reset_password(Role role);
    void toggle_disabled(Role role);
    void unlock_account(Role role);
    // 批量操作（学生 / 教师）
    void batch_toggle_selected(Role role);
    void batch_remove_selected(Role role);
    void batch_reset_selected(Role role);
    void batch_reset_all();
    void batch_add_teachers();
    GradeSystem& sys_;
    std::string admin_id_;
    QTableWidget* stu_table_ = nullptr;
    QTableWidget* tch_table_ = nullptr;
    QTableWidget* adm_table_ = nullptr;
    QTabWidget* inner_ = nullptr;
};

class AdminClassTab : public RefreshableTab {
public:
    AdminClassTab(GradeSystem& sys, const std::string& admin_id, QWidget* parent = nullptr);
    void refresh() override;
private:
    void add_class();
    void edit_class();
    void remove_class();
    GradeSystem& sys_;
    std::string admin_id_;
    QTableWidget* table_ = nullptr;
};

class AdminSubjectTab : public RefreshableTab {
public:
    AdminSubjectTab(GradeSystem& sys, const std::string& admin_id, QWidget* parent = nullptr);
    void refresh() override;
private:
    GradeSystem& sys_;
    std::string admin_id_;
    QListWidget* list_ = nullptr;
};

class AdminLogTab : public RefreshableTab {
public:
    AdminLogTab(GradeSystem& sys, const std::string& admin_id, QWidget* parent = nullptr);
    void refresh() override;
private:
    void clear_logs();
    GradeSystem& sys_;
    std::string admin_id_;
    QTableWidget* table_ = nullptr;
};

// 导入导出页：接入 C 的 DataImporter / DataExporter（include/extra/import_export.h）
class AdminImportTab : public RefreshableTab {
public:
    explicit AdminImportTab(GradeSystem& sys, const std::string& admin_id = std::string(),
                            QWidget* parent = nullptr);
    void refresh() override;
private:
    void reload_exams();
    void do_import(int kind, bool skip_bad);   // 0 学生 / 1 教师 / 2 成绩
    void show_export(const QString& action, const std::string& path, bool ok,
                     const std::string& error);
    GradeSystem& sys_;
    std::string admin_id_;
    QComboBox* class_combo_ = nullptr;
    QComboBox* exam_combo_ = nullptr;
    QComboBox* kind_combo_ = nullptr;
    QComboBox* subject_combo_ = nullptr;
    QComboBox* order_combo_ = nullptr;
    QLabel* result_ = nullptr;
    QPlainTextEdit* report_ = nullptr;
};

// 管理员 · 成绩管理：按学生查询/录入/修改成绩 + 按班级查看成绩单
class AdminScoresTab : public RefreshableTab {
public:
    AdminScoresTab(GradeSystem& sys, const std::string& admin_id, QWidget* parent = nullptr);
    void refresh() override;
private:
    void reload_students();
    void reload_exam_choices();
    void reload_student_records();
    void save_score();
    void sheet_refresh();
    GradeSystem& sys_;
    std::string admin_id_;
    QComboBox* stu_class_combo_ = nullptr;
    QComboBox* stu_combo_ = nullptr;
    QTableWidget* stu_table_ = nullptr;
    QComboBox* exam_combo_ = nullptr;
    QComboBox* subject_combo_ = nullptr;
    QDoubleSpinBox* score_ = nullptr;
    QLabel* msg_ = nullptr;
    QComboBox* sheet_class_combo_ = nullptr;
    QComboBox* sheet_exam_combo_ = nullptr;
    QPlainTextEdit* sheet_view_ = nullptr;
};

// 管理员 · 数据备份与恢复（接入 C 的 BackupManager）
class AdminBackupTab : public RefreshableTab {
public:
    AdminBackupTab(GradeSystem& sys, const std::string& admin_id, QWidget* parent = nullptr);
    void refresh() override;
private:
    void create_backup();
    void restore_selected();
    GradeSystem& sys_;
    std::string admin_id_;
    QListWidget* list_ = nullptr;
    QLabel* status_ = nullptr;
    std::vector<std::string> backup_paths_;
};

#endif // UI_TABS_H
