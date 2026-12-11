#ifndef GRADESYSTEM_H
#define GRADESYSTEM_H
#include "model.h"
#include <vector>
#include <memory>
#include <unordered_map>
#include <string>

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
    void append_log(const std::string& user_id, const std::string& role,
                    const std::string& action, const std::string& detail);

    // ---- 查询（B/C 只用这些，不碰私有 vector）----
    Student* find_student(const std::string& id);
    Teacher* find_teacher(const std::string& id);
    Admin*   find_admin(const std::string& id);
    const std::vector<std::unique_ptr<Student>>& all_students() const { return students_; }
    const std::vector<std::unique_ptr<Teacher>>& all_teachers() const { return teachers_; }
    std::vector<Student*> students_of_class(const std::string& class_id) const;
    const std::vector<std::string>& subjects() const { return subjects_; }
    const std::vector<class_info>& classes() const { return classes_; }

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
    bool set_score(const std::string& stu_id, const std::string& exam_name,
                   const std::string& subject, double score);   // 0~100 校验

    const std::string& data_dir() const { return data_dir_; }

private:
    bool load_students(const std::string& f);
    bool load_teachers(const std::string& f);
    bool load_admins(const std::string& f);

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
};

#endif
