#ifndef GRADESYSTEM_H
#define GRADESYSTEM_H
#include "model.h"
#include <vector>
#include <memory>
#include <unordered_map>
#include <string>

// ============================================================
//  批量导入的结果结构（C 的导入导出用）
//
//  约定：一次批量操作只在最后落盘一次；失败时 result.errors 里列出每一条
//  不合格记录（下标 + 定位信息 + 原因），调用方可以直接打印给用户。
// ============================================================
struct import_error {
    std::size_t index = 0;   // 该条记录在 batch 里的下标（从 0 开始）
    std::string key;         // 定位信息：学号，或 "学号/考试/科目"
    std::string reason;      // 人可读的失败原因
};

struct ImportResult {
    std::size_t total = 0;    // 提交条数
    std::size_t imported = 0; // 实际写入条数
    std::size_t skipped = 0;  // skip_bad 模式下被跳过的条数
    std::vector<import_error> errors;

    bool ok() const { return errors.empty() && imported == total; }
};

// 成绩导入的一行（外部 CSV/TXT 由业务层解析成这些行，JSON 库只管落盘）
struct score_row {
    std::string stu_id;
    std::string exam_name;
    std::string exam_date;   // 可空；空则用当天
    std::string subject;
    double score = 0.0;
};

class GradeSystem {
public:
    GradeSystem() = default;

    // ---- 生命周期 ----
    bool load(const std::string& dir = "data");
    bool save() const;
    void rebuild_index();

    // ---- 登录 / 账号 ----
    // 成功返回对象裸指针（生命周期归本类，不转移所有权），失败 nullptr
    User* login(Role r, const std::string& id, const std::string& pwd);
    bool modify_password(Role r, const std::string& id,
                         const std::string& oldpwd, const std::string& newpwd);
    bool reset_password(Role r, const std::string& id, const std::string& newpwd);
    bool set_disabled(Role r, const std::string& id, bool disabled);

    // ---- 登录失败锁定：仅学生账号 ----
    // 学生账号密码连续错 3 次锁定；锁定期内密码正确也不放行，需管理员 unlock_account/reset_password。
    // 教师 / 管理员账号永不锁定（is_locked 恒 false、failed_login_attempts 恒 0），
    // 这几个接口同时供 C 的 core_compat 编译期探测使用。
    static constexpr int max_login_attempts() { return 3; }
    bool is_locked(Role r, const std::string& id) const;
    int failed_login_attempts(Role r, const std::string& id) const;
    bool unlock_account(Role r, const std::string& id);

    // 审计日志：append_log 只改内存，不自己落盘。
    // 管理员端建议先 append_log(...) 再调用写方法，日志会随那次 save() 一起落盘
    void append_log(const std::string& user_id, const std::string& role,
                    const std::string& action, const std::string& detail);

    // ---- 查询（B/C 只用这些，不碰私有 vector）----
    Student* find_student(const std::string& id);
    Teacher* find_teacher(const std::string& id);
    Admin*   find_admin(const std::string& id);
    const std::vector<std::unique_ptr<Student>>& all_students() const { return students_; }
    const std::vector<std::unique_ptr<Teacher>>& all_teachers() const { return teachers_; }
    const std::vector<std::unique_ptr<Admin>>& all_admins() const { return admins_; }
    std::vector<Student*> students_of_class(const std::string& class_id) const;
    const std::vector<std::string>& subjects() const { return subjects_; }
    const std::vector<class_info>& classes() const { return classes_; }

    // ---- 审计日志（只读，C 的管理员端用来展示"谁做了什么"）----
    // logs.json 只保留最近 log_limit() 条，防止文件无限增长
    static constexpr std::size_t log_limit() { return 2000; }
    const std::vector<log_entry>& logs() const { return logs_; }
    // 最近 n 条，最新的在前；n = 0 表示全部（同样最新在前）
    std::vector<log_entry> recent_logs(std::size_t n = 0) const;
    // 清空全部日志并立即 save()；不自动追加新日志（调用方自己补审计记录）
    bool clear_logs();

    // ---- 班级 / 科目（A 提供，C 的管理员端使用）----
    // 数据仍落在 classes.json / subjects.json（persistence.cpp 已支持，无需改动）
    // 所有写操作内部自动 save()；返回 false 表示校验不通过，且不改动任何数据
    const class_info* find_class(const std::string& class_id) const;

    bool add_class(const class_info& c);            // class_id 去空白后不能为空/重复；
                                                    // head_teacher_id 非空时必须已存在
    bool update_class(const class_info& c);         // 按 class_id 定位，覆盖其余三个字段
    bool remove_class(const std::string& class_id); // 班内还有学生时拒绝；成功时顺带清掉
                                                    // 教师 teach_class_ids 里的引用
    bool assign_head_teacher(const std::string& class_id,
                             const std::string& teacher_id); // 空 teacher_id = 取消班主任
    bool set_student_class(const std::string& stu_id,
                           const std::string& class_id);     // 空 class_id = 取消分班
    bool add_teacher_class(const std::string& teacher_id,
                           const std::string& class_id);     // 幂等，B 的 classes_for_teacher 依赖它
    bool remove_teacher_class(const std::string& teacher_id,
                              const std::string& class_id);

    bool has_subject(const std::string& subject) const;
    bool add_subject(const std::string& subject);          // 去首尾空白，重复则拒绝
    bool remove_subject(const std::string& subject,
                        bool force = false);              // 仍有成绩引用时默认拒绝
    bool rename_subject(const std::string& from,
                        const std::string& to);           // 同步改所有学生成绩里的科目名
    std::size_t count_scores_of_subject(const std::string& subject) const;

    // ---- 写操作（内部自动 save）----
    bool add_student(std::unique_ptr<Student> s);
    bool add_teacher(std::unique_ptr<Teacher> t);
    bool add_admin(std::unique_ptr<Admin> a);
    bool remove_student(const std::string& id);

    // ---- 账号资料维护（C 的管理员端使用）----
    // 资料更新是"整表覆盖"：传空串即清空该字段，UI 自己保证必填项非空
    bool update_student_profile(const std::string& id, const std::string& name,
                                const std::string& gender, const std::string& grade,
                                const std::string& phone);
    bool update_teacher_profile(const std::string& id, const std::string& name);
    bool set_teacher_subjects(const std::string& id,
                              const std::vector<std::string>& subjects); // 去空白/去重/丢空项
    // 删除教师会把他名下班主任引用一并清空；删除管理员至少要留一个
    bool remove_teacher(const std::string& id);
    bool remove_admin(const std::string& id);

    bool set_score(const std::string& stu_id, const std::string& exam_name,
                   const std::string& subject, double score);   // 0~100 校验

    // ---- 批量导入（内部只 save() 一次；整批校验通过才落盘）----
    // skip_bad = false：全或无，任何一条不合格都不写数据，返回 false
    // skip_bad = true ：跳过不合格记录，写入合格的，result.skipped 计数
    // 返回 true 表示至少写入了一条且已成功落盘
    bool import_students_batch(const std::vector<Student>& batch,
                               ImportResult& result, bool skip_bad = false);
    // 教师批量导入：工号/姓名/初始密码/任教科目/任教班级；规则与学生一致
    bool import_teachers_batch(const std::vector<Teacher>& batch,
                               ImportResult& result, bool skip_bad = false);
    bool import_scores_batch(const std::vector<score_row>& batch,
                             ImportResult& result, bool skip_bad = false);

    const std::string& data_dir() const { return data_dir_; }

private:
    // 按角色 + 账号查人（登录、锁定状态查询共用）
    User* find_user(Role r, const std::string& id);
    const User* find_user(Role r, const std::string& id) const;

    bool load_students(const std::string& f);
    bool load_teachers(const std::string& f);
    bool load_admins(const std::string& f);

    // 往学生的 grades 里写入一条成绩但不落盘（set_score 与批量导入共用）
    static bool apply_score(Student& s, const std::string& exam_name,
                            const std::string& exam_date, const std::string& subject,
                            double score);

    // load 发现文件损坏时调用：备份成 <文件>.bak、禁止后续 save，避免覆盖原始数据
    bool poison_load(const std::string& file, const std::string& reason);

    // 日志超过上限时丢掉最旧的，保持最近 log_limit() 条
    void trim_logs();

    std::string data_dir_ = "data";
    std::vector<std::unique_ptr<Student>> students_;
    std::vector<std::unique_ptr<Teacher>> teachers_;
    std::vector<std::unique_ptr<Admin>>   admins_;
    std::vector<class_info>   classes_;
    std::vector<std::string>  subjects_;
    std::vector<log_entry>    logs_;

    // 索引只存下标，不进文件；load 后 rebuild
    std::unordered_map<std::string, size_t> stu_index_;
    std::unordered_map<std::string, size_t> teacher_index_;
    std::unordered_map<std::string, size_t> admin_index_;

    // load 有任何一个文件损坏就置 true，之后 save() 一律拒绝（宁可不存，也不覆盖）
    bool save_blocked_ = false;
};

#endif
