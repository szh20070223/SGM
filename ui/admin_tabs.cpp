#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QTabWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <memory>
#include <vector>

#include "tabs.h"

namespace {

void log_admin(GradeSystem& sys, const std::string& admin_id,
               const std::string& action, const std::string& detail) {
    sys.append_log(admin_id, "管理员", action, detail);
}

std::string selected_id(const QTableWidget* t) {
    const int row = selected_row(t);
    if (row < 0) return {};
    if (const QTableWidgetItem* item = t->item(row, 0)) return item->text().toStdString();
    return {};
}

// 简易多字段对话框：若干行文本 / 下拉 + 确定 / 取消
class FormDialog : public QDialog {
public:
    explicit FormDialog(const QString& title, QWidget* parent = nullptr) : QDialog(parent) {
        setWindowTitle(title);
        setMinimumWidth(360);
        layout_ = new QFormLayout(this);
        buttons_ = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
        connect(buttons_, &QDialogButtonBox::accepted, this, &QDialog::accept);
        connect(buttons_, &QDialogButtonBox::rejected, this, &QDialog::reject);
    }
    void add_line(const QString& label, const QString& value, bool read_only = false) {
        auto* e = new QLineEdit(value, this);
        e->setReadOnly(read_only);
        layout_->addRow(label, e);
        lines_.push_back(e);
    }
    void add_combo(const QString& label, const QStringList& items, int current) {
        auto* c = new QComboBox(this);
        c->addItems(items);
        if (current >= 0 && current < items.size()) c->setCurrentIndex(current);
        layout_->addRow(label, c);
        combos_.push_back(c);
    }
    void finish() { layout_->addRow(buttons_); }

    QString line(int i) const {
        return lines_[static_cast<std::size_t>(i)]->text().trimmed();
    }
    int combo(int i) const {
        return combos_[static_cast<std::size_t>(i)]->currentIndex();
    }

private:
    QFormLayout* layout_ = nullptr;
    QDialogButtonBox* buttons_ = nullptr;
    std::vector<QLineEdit*> lines_;
    std::vector<QComboBox*> combos_;
};

QStringList teacher_choices(const GradeSystem& sys) {
    QStringList items;
    items << QStringLiteral("（无）");
    for (const auto& t : sys.all_teachers())
        if (t) items << (qs(t->acc.id) + QStringLiteral(" ") + qs(t->acc.name));
    return items;
}

} // namespace

// ============================================================
//  管理员：账号管理
// ============================================================
AdminAccountsTab::AdminAccountsTab(GradeSystem& sys, const std::string& admin_id,
                                   QWidget* parent)
    : RefreshableTab(parent), sys_(sys), admin_id_(admin_id) {
    inner_ = new QTabWidget(this);

    // ---- 学生 ----
    auto* stu_page = new QWidget(this);
    stu_table_ = make_table({"学号", "姓名", "性别", "年级", "班级", "电话", "状态"}, stu_page);
    auto* stu_btns = new QHBoxLayout;
    auto* b_new_s = new QPushButton(QStringLiteral("新建学生"), this);
    auto* b_edit_s = new QPushButton(QStringLiteral("编辑资料"), this);
    auto* b_move_s = new QPushButton(QStringLiteral("分班"), this);
    auto* b_pwd_s = new QPushButton(QStringLiteral("重置密码"), this);
    auto* b_dis_s = new QPushButton(QStringLiteral("禁用/启用"), this);
    auto* b_del_s = new QPushButton(QStringLiteral("删除"), this);
    stu_btns->addWidget(b_new_s); stu_btns->addWidget(b_edit_s); stu_btns->addWidget(b_move_s);
    stu_btns->addWidget(b_pwd_s); stu_btns->addWidget(b_dis_s); stu_btns->addWidget(b_del_s);
    stu_btns->addStretch();
    auto* stu_layout = new QVBoxLayout(stu_page);
    stu_layout->addLayout(stu_btns);
    stu_layout->addWidget(stu_table_, 1);

    connect(b_new_s, &QPushButton::clicked, this, [this] { add_student(); });
    connect(b_edit_s, &QPushButton::clicked, this, [this] { edit_student(); });
    connect(b_move_s, &QPushButton::clicked, this, [this] { move_student(); });
    connect(b_pwd_s, &QPushButton::clicked, this, [this] { reset_password(Role::Student); });
    connect(b_dis_s, &QPushButton::clicked, this, [this] { toggle_disabled(Role::Student); });
    connect(b_del_s, &QPushButton::clicked, this, [this] { remove_student(); });

    // ---- 教师 ----
    auto* tch_page = new QWidget(this);
    tch_table_ = make_table({"工号", "姓名", "任教班级", "任教科目", "状态"}, tch_page);
    auto* tch_btns = new QHBoxLayout;
    auto* b_new_t = new QPushButton(QStringLiteral("新建教师"), this);
    auto* b_edit_t = new QPushButton(QStringLiteral("编辑姓名"), this);
    auto* b_subj_t = new QPushButton(QStringLiteral("任教科目"), this);
    auto* b_cls_t = new QPushButton(QStringLiteral("任教班级"), this);
    auto* b_pwd_t = new QPushButton(QStringLiteral("重置密码"), this);
    auto* b_dis_t = new QPushButton(QStringLiteral("禁用/启用"), this);
    auto* b_del_t = new QPushButton(QStringLiteral("删除"), this);
    tch_btns->addWidget(b_new_t); tch_btns->addWidget(b_edit_t); tch_btns->addWidget(b_subj_t);
    tch_btns->addWidget(b_cls_t); tch_btns->addWidget(b_pwd_t); tch_btns->addWidget(b_dis_t);
    tch_btns->addWidget(b_del_t); tch_btns->addStretch();
    auto* tch_layout = new QVBoxLayout(tch_page);
    tch_layout->addLayout(tch_btns);
    tch_layout->addWidget(tch_table_, 1);

    connect(b_new_t, &QPushButton::clicked, this, [this] { add_teacher(); });
    connect(b_edit_t, &QPushButton::clicked, this, [this] { edit_teacher(); });
    connect(b_subj_t, &QPushButton::clicked, this, [this] { set_teacher_subjects(); });
    connect(b_cls_t, &QPushButton::clicked, this, [this] { set_teacher_classes(); });
    connect(b_pwd_t, &QPushButton::clicked, this, [this] { reset_password(Role::Teacher); });
    connect(b_dis_t, &QPushButton::clicked, this, [this] { toggle_disabled(Role::Teacher); });
    connect(b_del_t, &QPushButton::clicked, this, [this] { remove_teacher(); });

    // ---- 管理员 ----
    auto* adm_page = new QWidget(this);
    adm_table_ = make_table({"账号", "姓名", "状态"}, adm_page);
    auto* adm_btns = new QHBoxLayout;
    auto* b_new_a = new QPushButton(QStringLiteral("新建管理员"), this);
    auto* b_pwd_a = new QPushButton(QStringLiteral("重置密码"), this);
    auto* b_dis_a = new QPushButton(QStringLiteral("禁用/启用"), this);
    auto* b_del_a = new QPushButton(QStringLiteral("删除"), this);
    adm_btns->addWidget(b_new_a); adm_btns->addWidget(b_pwd_a);
    adm_btns->addWidget(b_dis_a); adm_btns->addWidget(b_del_a); adm_btns->addStretch();
    auto* adm_layout = new QVBoxLayout(adm_page);
    adm_layout->addLayout(adm_btns);
    adm_layout->addWidget(adm_table_, 1);

    connect(b_new_a, &QPushButton::clicked, this, [this] { add_admin(); });
    connect(b_pwd_a, &QPushButton::clicked, this, [this] { reset_password(Role::Admin); });
    connect(b_dis_a, &QPushButton::clicked, this, [this] { toggle_disabled(Role::Admin); });
    connect(b_del_a, &QPushButton::clicked, this, [this] { remove_admin(); });

    inner_->addTab(stu_page, QStringLiteral("学生"));
    inner_->addTab(tch_page, QStringLiteral("教师"));
    inner_->addTab(adm_page, QStringLiteral("管理员"));

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(inner_, 1);
    refresh();
}

void AdminAccountsTab::refresh() {
    reload_students();
    reload_teachers();
    reload_admins();
}

void AdminAccountsTab::reload_students() {
    stu_table_->setRowCount(0);
    for (const auto& p : sys_.all_students()) {
        if (!p) continue;
        const int row = stu_table_->rowCount();
        stu_table_->insertRow(row);
        set_cell(stu_table_, row, 0, qs(p->acc.id));
        set_cell(stu_table_, row, 1, qs(p->acc.name));
        set_cell(stu_table_, row, 2, p->gender.empty() ? QStringLiteral("-") : qs(p->gender));
        set_cell(stu_table_, row, 3, p->grade.empty() ? QStringLiteral("-") : qs(p->grade));
        set_cell(stu_table_, row, 4, p->class_id.empty() ? QStringLiteral("（未分班）")
                                                         : qs(class_label(sys_, p->class_id)));
        set_cell(stu_table_, row, 5, p->phone.empty() ? QStringLiteral("-") : qs(p->phone));
        set_cell(stu_table_, row, 6, p->acc.disabled ? QStringLiteral("已禁用") : QStringLiteral("正常"));
    }
}

void AdminAccountsTab::reload_teachers() {
    tch_table_->setRowCount(0);
    for (const auto& p : sys_.all_teachers()) {
        if (!p) continue;
        const int row = tch_table_->rowCount();
        tch_table_->insertRow(row);
        QStringList cls;
        for (const auto& cid : p->teach_class_ids) cls << qs(class_label(sys_, cid));
        const QStringList subs = [&] { QStringList l; for (const auto& s : p->subjects) l << qs(s); return l; }();
        set_cell(tch_table_, row, 0, qs(p->acc.id));
        set_cell(tch_table_, row, 1, qs(p->acc.name));
        set_cell(tch_table_, row, 2, cls.isEmpty() ? QStringLiteral("（未分配）") : cls.join(QStringLiteral("、")));
        set_cell(tch_table_, row, 3, subs.isEmpty() ? QStringLiteral("-") : subs.join(QStringLiteral("、")));
        set_cell(tch_table_, row, 4, p->acc.disabled ? QStringLiteral("已禁用") : QStringLiteral("正常"));
    }
}

void AdminAccountsTab::reload_admins() {
    adm_table_->setRowCount(0);
    for (const auto& p : sys_.all_admins()) {
        if (!p) continue;
        const int row = adm_table_->rowCount();
        adm_table_->insertRow(row);
        set_cell(adm_table_, row, 0, qs(p->acc.id));
        set_cell(adm_table_, row, 1, qs(p->acc.name));
        set_cell(adm_table_, row, 2, p->acc.disabled ? QStringLiteral("已禁用") : QStringLiteral("正常"));
    }
}

void AdminAccountsTab::add_student() {
    FormDialog dlg(QStringLiteral("新建学生"), this);
    dlg.add_line(QStringLiteral("学号"), QString());
    dlg.add_line(QStringLiteral("姓名"), QString());
    dlg.add_line(QStringLiteral("性别"), QString());
    dlg.add_line(QStringLiteral("年级"), QString());
    QStringList cls{QStringLiteral("（暂不分班）")};
    for (const auto& c : sys_.classes()) cls << (qs(c.class_id) + QStringLiteral(" ") + qs(c.class_name));
    dlg.add_combo(QStringLiteral("班级"), cls, 0);
    dlg.add_line(QStringLiteral("电话"), QString());
    dlg.add_line(QStringLiteral("初始密码"), QStringLiteral("123456"));
    dlg.finish();
    if (dlg.exec() != QDialog::Accepted) return;

    auto s = std::make_unique<Student>();
    s->acc.id = ss(dlg.line(0));
    s->acc.name = ss(dlg.line(1));
    s->gender = ss(dlg.line(2));
    s->grade = ss(dlg.line(3));
    const int ci = dlg.combo(4);
    if (ci >= 1) s->class_id = sys_.classes()[static_cast<std::size_t>(ci - 1)].class_id;
    s->phone = ss(dlg.line(5));
    s->acc.pwd = ss(dlg.line(6));
    log_admin(sys_, admin_id_, "add_student", "新建学生: " + s->acc.id);
    if (!sys_.add_student(std::move(s))) {
        QMessageBox::warning(this, QStringLiteral("新建失败"), QStringLiteral("学号为空、重复，或初始密码不合法。"));
        return;
    }
    reload_students();
}

void AdminAccountsTab::edit_student() {
    const std::string id = selected_id(stu_table_);
    if (id.empty()) { QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请先选择一名学生。")); return; }
    const Student* s = sys_.find_student(id);
    if (s == nullptr) return;
    FormDialog dlg(QStringLiteral("编辑学生资料"), this);
    dlg.add_line(QStringLiteral("姓名"), qs(s->acc.name));
    dlg.add_line(QStringLiteral("性别"), qs(s->gender));
    dlg.add_line(QStringLiteral("年级"), qs(s->grade));
    dlg.add_line(QStringLiteral("电话"), qs(s->phone));
    dlg.finish();
    if (dlg.exec() != QDialog::Accepted) return;
    log_admin(sys_, admin_id_, "edit_student", "修改学生资料: " + id);
    if (!sys_.update_student_profile(id, ss(dlg.line(0)), ss(dlg.line(1)), ss(dlg.line(2)), ss(dlg.line(3))))
        QMessageBox::warning(this, QStringLiteral("失败"), QStringLiteral("学生不存在或资料不合法。"));
    reload_students();
}

void AdminAccountsTab::move_student() {
    const std::string id = selected_id(stu_table_);
    if (id.empty()) { QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请先选择一名学生。")); return; }
    const Student* s = sys_.find_student(id);
    if (s == nullptr) return;
    QStringList cls{QStringLiteral("（取消分班）")};
    for (const auto& c : sys_.classes()) cls << (qs(c.class_id) + QStringLiteral(" ") + qs(c.class_name));
    int current = 0;
    for (int i = 1; i < cls.size(); ++i)
        if (cls[i].startsWith(qs(s->class_id) + QStringLiteral(" "))) current = i;
    bool ok = false;
    const QString choice = QInputDialog::getItem(this, QStringLiteral("分班"), QStringLiteral("选择班级："),
                                                 cls, current, false, &ok);
    if (!ok) return;
    int idx = cls.indexOf(choice);
    const std::string cid = idx >= 1 ? sys_.classes()[static_cast<std::size_t>(idx - 1)].class_id : std::string();
    log_admin(sys_, admin_id_, "set_student_class", "分班: " + id + " -> " + (cid.empty() ? "未分班" : cid));
    if (!sys_.set_student_class(id, cid))
        QMessageBox::warning(this, QStringLiteral("失败"), QStringLiteral("班级不存在或学生不存在。"));
    reload_students();
}

void AdminAccountsTab::remove_student() {
    const std::string id = selected_id(stu_table_);
    if (id.empty()) { QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请先选择一名学生。")); return; }
    if (QMessageBox::question(this, QStringLiteral("确认删除"),
                              QStringLiteral("确定删除学生 %1 吗？该学生的成绩记录会一并删除。").arg(qs(id)))
        != QMessageBox::Yes) return;
    log_admin(sys_, admin_id_, "remove_student", "删除学生: " + id);
    if (!sys_.remove_student(id))
        QMessageBox::warning(this, QStringLiteral("失败"), QStringLiteral("学生不存在。"));
    reload_students();
}

void AdminAccountsTab::add_teacher() {
    FormDialog dlg(QStringLiteral("新建教师"), this);
    dlg.add_line(QStringLiteral("工号"), QString());
    dlg.add_line(QStringLiteral("姓名"), QString());
    dlg.add_line(QStringLiteral("初始密码"), QStringLiteral("123456"));
    dlg.add_line(QStringLiteral("任教科目"), QStringLiteral("（逗号分隔，可空）"));
    dlg.finish();
    if (dlg.exec() != QDialog::Accepted) return;

    auto t = std::make_unique<Teacher>();
    t->acc.id = ss(dlg.line(0));
    t->acc.name = ss(dlg.line(1));
    t->acc.pwd = ss(dlg.line(2));
    t->subjects = parse_list(dlg.line(3));
    log_admin(sys_, admin_id_, "add_teacher", "新建教师: " + t->acc.id);
    if (!sys_.add_teacher(std::move(t))) {
        QMessageBox::warning(this, QStringLiteral("新建失败"), QStringLiteral("工号为空、重复，或初始密码不合法。"));
        return;
    }
    reload_teachers();
}

void AdminAccountsTab::edit_teacher() {
    const std::string id = selected_id(tch_table_);
    if (id.empty()) { QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请先选择一名教师。")); return; }
    const Teacher* t = sys_.find_teacher(id);
    if (t == nullptr) return;
    bool ok = false;
    const QString name = QInputDialog::getText(this, QStringLiteral("编辑教师姓名"), QStringLiteral("姓名："),
                                               QLineEdit::Normal, qs(t->acc.name), &ok);
    if (!ok) return;
    log_admin(sys_, admin_id_, "edit_teacher", "修改教师姓名: " + id);
    if (!sys_.update_teacher_profile(id, ss(name)))
        QMessageBox::warning(this, QStringLiteral("失败"), QStringLiteral("教师不存在。"));
    reload_teachers();
}

void AdminAccountsTab::set_teacher_subjects() {
    const std::string id = selected_id(tch_table_);
    if (id.empty()) { QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请先选择一名教师。")); return; }
    const Teacher* t = sys_.find_teacher(id);
    if (t == nullptr) return;
    QStringList current;
    for (const auto& s : t->subjects) current << qs(s);
    bool ok = false;
    const QString text = QInputDialog::getText(
        this, QStringLiteral("任教科目"), QStringLiteral("科目（逗号分隔，可清空）："),
        QLineEdit::Normal, current.join(QStringLiteral("、")), &ok);
    if (!ok) return;
    const std::vector<std::string> subjects = parse_list(text);
    log_admin(sys_, admin_id_, "set_teacher_subjects", "设置任教科目: " + id);
    if (!sys_.set_teacher_subjects(id, subjects))
        QMessageBox::warning(this, QStringLiteral("失败"), QStringLiteral("教师不存在。"));
    reload_teachers();
}

void AdminAccountsTab::set_teacher_classes() {
    const std::string id = selected_id(tch_table_);
    if (id.empty()) { QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请先选择一名教师。")); return; }
    const Teacher* t = sys_.find_teacher(id);
    if (t == nullptr) return;

    QDialog dlg(this);
    dlg.setWindowTitle(QStringLiteral("任教班级"));
    auto* layout = new QVBoxLayout(&dlg);
    layout->addWidget(new QLabel(QStringLiteral("勾选该教师可操作的班级："), &dlg));
    std::vector<QCheckBox*> boxes;
    for (const auto& c : sys_.classes()) {
        auto* cb = new QCheckBox(qs(c.class_id) + QStringLiteral(" ") + qs(c.class_name), &dlg);
        cb->setChecked(std::find(t->teach_class_ids.begin(), t->teach_class_ids.end(), c.class_id)
                       != t->teach_class_ids.end());
        layout->addWidget(cb);
        boxes.push_back(cb);
    }
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    layout->addWidget(buttons);
    if (dlg.exec() != QDialog::Accepted) return;

    log_admin(sys_, admin_id_, "set_teacher_classes", "设置任教班级: " + id);
    for (std::size_t i = 0; i < boxes.size(); ++i) {
        const std::string cid = sys_.classes()[i].class_id;
        const bool checked = boxes[i]->isChecked();
        const bool was = std::find(t->teach_class_ids.begin(), t->teach_class_ids.end(), cid)
                         != t->teach_class_ids.end();
        if (checked && !was) sys_.add_teacher_class(id, cid);
        if (!checked && was) sys_.remove_teacher_class(id, cid);
    }
    reload_teachers();
}

void AdminAccountsTab::remove_teacher() {
    const std::string id = selected_id(tch_table_);
    if (id.empty()) { QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请先选择一名教师。")); return; }
    if (QMessageBox::question(this, QStringLiteral("确认删除"),
                              QStringLiteral("确定删除教师 %1 吗？").arg(qs(id))) != QMessageBox::Yes) return;
    log_admin(sys_, admin_id_, "remove_teacher", "删除教师: " + id);
    if (!sys_.remove_teacher(id))
        QMessageBox::warning(this, QStringLiteral("失败"), QStringLiteral("教师不存在。"));
    reload_teachers();
}

void AdminAccountsTab::add_admin() {
    FormDialog dlg(QStringLiteral("新建管理员"), this);
    dlg.add_line(QStringLiteral("账号"), QString());
    dlg.add_line(QStringLiteral("姓名"), QString());
    dlg.add_line(QStringLiteral("初始密码"), QStringLiteral("123456"));
    dlg.finish();
    if (dlg.exec() != QDialog::Accepted) return;

    auto a = std::make_unique<Admin>();
    a->acc.id = ss(dlg.line(0));
    a->acc.name = ss(dlg.line(1));
    a->acc.pwd = ss(dlg.line(2));
    log_admin(sys_, admin_id_, "add_admin", "新建管理员: " + a->acc.id);
    if (!sys_.add_admin(std::move(a))) {
        QMessageBox::warning(this, QStringLiteral("新建失败"), QStringLiteral("账号为空、重复，或初始密码不合法。"));
        return;
    }
    reload_admins();
}

void AdminAccountsTab::remove_admin() {
    const std::string id = selected_id(adm_table_);
    if (id.empty()) { QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请先选择一名管理员。")); return; }
    if (id == admin_id_) {
        QMessageBox::warning(this, QStringLiteral("不允许"), QStringLiteral("不能删除当前登录的管理员账号。"));
        return;
    }
    if (QMessageBox::question(this, QStringLiteral("确认删除"),
                              QStringLiteral("确定删除管理员 %1 吗？").arg(qs(id))) != QMessageBox::Yes) return;
    log_admin(sys_, admin_id_, "remove_admin", "删除管理员: " + id);
    if (!sys_.remove_admin(id))
        QMessageBox::warning(this, QStringLiteral("失败"), QStringLiteral("至少要保留一个管理员。"));
    reload_admins();
}

void AdminAccountsTab::reset_password(Role role) {
    QTableWidget* table = role == Role::Student ? stu_table_
                        : role == Role::Teacher ? tch_table_ : adm_table_;
    const std::string id = selected_id(table);
    if (id.empty()) { QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请先选择账号。")); return; }
    bool ok = false;
    const QString pwd = QInputDialog::getText(this, QStringLiteral("重置密码"), QStringLiteral("新密码："),
                                              QLineEdit::Password, QString(), &ok);
    if (!ok) return;
    if (pwd.size() < 4) { QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("密码至少 4 位。")); return; }
    log_admin(sys_, admin_id_, "reset_password", "重置密码: " + id);
    if (!sys_.reset_password(role, id, ss(pwd)))
        QMessageBox::warning(this, QStringLiteral("失败"), QStringLiteral("账号不存在。"));
}

void AdminAccountsTab::toggle_disabled(Role role) {
    QTableWidget* table = role == Role::Student ? stu_table_
                        : role == Role::Teacher ? tch_table_ : adm_table_;
    const std::string id = selected_id(table);
    if (id.empty()) { QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请先选择账号。")); return; }
    if (role == Role::Admin && id == admin_id_) {
        QMessageBox::warning(this, QStringLiteral("不允许"), QStringLiteral("不能禁用当前登录的管理员账号。"));
        return;
    }
    User* u = role == Role::Student ? static_cast<User*>(sys_.find_student(id))
           : role == Role::Teacher ? static_cast<User*>(sys_.find_teacher(id))
                                   : static_cast<User*>(sys_.find_admin(id));
    if (u == nullptr) { QMessageBox::warning(this, QStringLiteral("失败"), QStringLiteral("账号不存在。")); return; }
    const bool target = !u->acc.disabled;
    log_admin(sys_, admin_id_, "set_disabled", (target ? "禁用: " : "启用: ") + id);
    sys_.set_disabled(role, id, target);
    refresh();
}

// ============================================================
//  管理员：班级
// ============================================================
AdminClassTab::AdminClassTab(GradeSystem& sys, const std::string& admin_id, QWidget* parent)
    : RefreshableTab(parent), sys_(sys), admin_id_(admin_id) {
    table_ = make_table({"编号", "名称", "年级", "班主任"}, this);
    auto* b_new = new QPushButton(QStringLiteral("新建班级"), this);
    auto* b_edit = new QPushButton(QStringLiteral("编辑班级"), this);
    auto* b_del = new QPushButton(QStringLiteral("删除班级"), this);
    auto* btns = new QHBoxLayout;
    btns->addWidget(b_new); btns->addWidget(b_edit); btns->addWidget(b_del); btns->addStretch();
    auto* layout = new QVBoxLayout(this);
    layout->addLayout(btns);
    layout->addWidget(table_, 1);
    connect(b_new, &QPushButton::clicked, this, [this] { add_class(); });
    connect(b_edit, &QPushButton::clicked, this, [this] { edit_class(); });
    connect(b_del, &QPushButton::clicked, this, [this] { remove_class(); });
    refresh();
}

void AdminClassTab::refresh() {
    table_->setRowCount(0);
    for (const auto& c : sys_.classes()) {
        const int row = table_->rowCount();
        table_->insertRow(row);
        set_cell(table_, row, 0, qs(c.class_id));
        set_cell(table_, row, 1, qs(c.class_name));
        set_cell(table_, row, 2, qs(c.grade));
        set_cell(table_, row, 3, c.head_teacher_id.empty() ? QStringLiteral("（无）")
                                                           : qs(c.head_teacher_id));
    }
}

void AdminClassTab::add_class() {
    FormDialog dlg(QStringLiteral("新建班级"), this);
    dlg.add_line(QStringLiteral("编号"), QString());
    dlg.add_line(QStringLiteral("名称"), QString());
    dlg.add_line(QStringLiteral("年级"), QString());
    const QStringList choices = teacher_choices(sys_);
    dlg.add_combo(QStringLiteral("班主任"), choices, 0);
    dlg.finish();
    if (dlg.exec() != QDialog::Accepted) return;

    class_info c;
    c.class_id = ss(dlg.line(0));
    c.class_name = ss(dlg.line(1));
    c.grade = ss(dlg.line(2));
    const int ti = dlg.combo(3);
    if (ti >= 1) c.head_teacher_id = sys_.all_teachers()[static_cast<std::size_t>(ti - 1)]->acc.id;
    log_admin(sys_, admin_id_, "add_class", "新建班级: " + c.class_id);
    if (!sys_.add_class(c))
        QMessageBox::warning(this, QStringLiteral("失败"), QStringLiteral("班级编号为空/重复，或班主任不存在。"));
    refresh();
}

void AdminClassTab::edit_class() {
    const std::string id = selected_id(table_);
    if (id.empty()) { QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请先选择一个班级。")); return; }
    const class_info* c = sys_.find_class(id);
    if (c == nullptr) return;
    const int cur_teacher = [&] {
        for (int i = 0; i < static_cast<int>(sys_.all_teachers().size()); ++i)
            if (sys_.all_teachers()[static_cast<std::size_t>(i)]->acc.id == c->head_teacher_id) return i + 1;
        return 0;
    }();
    FormDialog dlg(QStringLiteral("编辑班级"), this);
    dlg.add_line(QStringLiteral("编号"), qs(c->class_id), true);
    dlg.add_line(QStringLiteral("名称"), qs(c->class_name));
    dlg.add_line(QStringLiteral("年级"), qs(c->grade));
    dlg.add_combo(QStringLiteral("班主任"), teacher_choices(sys_), cur_teacher);
    dlg.finish();
    if (dlg.exec() != QDialog::Accepted) return;

    class_info x = *c;
    x.class_name = ss(dlg.line(1));
    x.grade = ss(dlg.line(2));
    const int ti = dlg.combo(3);
    x.head_teacher_id = ti >= 1 ? sys_.all_teachers()[static_cast<std::size_t>(ti - 1)]->acc.id : std::string();
    log_admin(sys_, admin_id_, "update_class", "修改班级: " + id);
    if (!sys_.update_class(x))
        QMessageBox::warning(this, QStringLiteral("失败"), QStringLiteral("班级不存在或班主任不存在。"));
    refresh();
}

void AdminClassTab::remove_class() {
    const std::string id = selected_id(table_);
    if (id.empty()) { QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请先选择一个班级。")); return; }
    if (QMessageBox::question(this, QStringLiteral("确认删除"),
                              QStringLiteral("确定删除班级 %1 吗？").arg(qs(id))) != QMessageBox::Yes) return;
    log_admin(sys_, admin_id_, "remove_class", "删除班级: " + id);
    if (!sys_.remove_class(id))
        QMessageBox::warning(this, QStringLiteral("失败"), QStringLiteral("班级不存在或班内还有学生。"));
    refresh();
}

// ============================================================
//  管理员：科目
// ============================================================
AdminSubjectTab::AdminSubjectTab(GradeSystem& sys, const std::string& admin_id,
                                 QWidget* parent)
    : RefreshableTab(parent), sys_(sys), admin_id_(admin_id) {
    list_ = new QListWidget(this);
    auto* b_add = new QPushButton(QStringLiteral("新增科目"), this);
    auto* b_rename = new QPushButton(QStringLiteral("改名"), this);
    auto* b_del = new QPushButton(QStringLiteral("删除"), this);
    auto* btns = new QHBoxLayout;
    btns->addWidget(b_add); btns->addWidget(b_rename); btns->addWidget(b_del); btns->addStretch();
    auto* layout = new QVBoxLayout(this);
    layout->addLayout(btns);
    layout->addWidget(list_, 1);

    connect(b_add, &QPushButton::clicked, this, [this] {
        bool ok = false;
        const QString name = QInputDialog::getText(this, QStringLiteral("新增科目"), QStringLiteral("科目名称："),
                                                   QLineEdit::Normal, QString(), &ok);
        if (!ok) return;
        log_admin(sys_, admin_id_, "add_subject", "新增科目: " + ss(name.trimmed()));
        if (!sys_.add_subject(ss(name))) QMessageBox::warning(this, QStringLiteral("失败"), QStringLiteral("名称为空或已存在。"));
        refresh();
    });
    connect(b_rename, &QPushButton::clicked, this, [this] {
        if (list_->currentItem() == nullptr) { QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请先选择一个科目。")); return; }
        const std::string from = ss(list_->currentItem()->text());
        bool ok = false;
        const QString to = QInputDialog::getText(this, QStringLiteral("科目改名"), QStringLiteral("新名称："),
                                                 QLineEdit::Normal, qs(from), &ok);
        if (!ok) return;
        log_admin(sys_, admin_id_, "rename_subject", "科目改名: " + from + " -> " + ss(to.trimmed()));
        if (!sys_.rename_subject(from, ss(to))) QMessageBox::warning(this, QStringLiteral("失败"), QStringLiteral("目标名称为空、已存在或原科目不存在。"));
        refresh();
    });
    connect(b_del, &QPushButton::clicked, this, [this] {
        if (list_->currentItem() == nullptr) { QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请先选择一个科目。")); return; }
        const std::string name = ss(list_->currentItem()->text());
        const std::size_t used = sys_.count_scores_of_subject(name);
        bool force = false;
        if (used > 0) {
            if (QMessageBox::question(this, QStringLiteral("确认强删"),
                                      QStringLiteral("科目 %1 仍有 %2 条成绩引用，确定强删吗？（历史成绩会保留原科目名）")
                                          .arg(qs(name)).arg(used)) != QMessageBox::Yes) return;
            force = true;
        } else if (QMessageBox::question(this, QStringLiteral("确认删除"),
                                         QStringLiteral("确定删除科目 %1 吗？").arg(qs(name))) != QMessageBox::Yes) return;
        log_admin(sys_, admin_id_, "remove_subject", "删除科目: " + name);
        if (!sys_.remove_subject(name, force)) QMessageBox::warning(this, QStringLiteral("失败"), QStringLiteral("科目不存在。"));
        refresh();
    });
    refresh();
}

void AdminSubjectTab::refresh() {
    list_->clear();
    for (const auto& s : sys_.subjects()) list_->addItem(qs(s));
}

// ============================================================
//  管理员：审计日志
// ============================================================
AdminLogTab::AdminLogTab(GradeSystem& sys, QWidget* parent)
    : RefreshableTab(parent), sys_(sys) {
    table_ = make_table({"时间", "用户", "角色", "动作", "详情"}, this);
    auto* refresh_btn = new QPushButton(QStringLiteral("刷新"), this);
    auto* top = new QHBoxLayout;
    top->addWidget(new QLabel(QStringLiteral("最近 300 条（最新在前）"), this));
    top->addStretch();
    top->addWidget(refresh_btn);
    auto* layout = new QVBoxLayout(this);
    layout->addLayout(top);
    layout->addWidget(table_, 1);
    connect(refresh_btn, &QPushButton::clicked, this, [this] { refresh(); });
    refresh();
}

void AdminLogTab::refresh() {
    const auto logs = sys_.recent_logs(300);
    table_->setRowCount(static_cast<int>(logs.size()));
    for (int i = 0; i < static_cast<int>(logs.size()); ++i) {
        const log_entry& l = logs[static_cast<std::size_t>(i)];
        set_cell(table_, i, 0, qs(l.time));
        set_cell(table_, i, 1, qs(l.user_id));
        set_cell(table_, i, 2, qs(l.role));
        set_cell(table_, i, 3, qs(l.action));
        set_cell(table_, i, 4, qs(l.detail));
    }
}

// ============================================================
//  管理员：导入导出（占位，等 C 的模块发布后接入）
// ============================================================
AdminImportTab::AdminImportTab(QWidget* parent) : RefreshableTab(parent) {
    auto* label = new QLabel(
        QStringLiteral("导入导出模块（C 负责）发布后在这里接入。\n"
                       "当前可以先用控制台版的管理员菜单完成导入导出。"), this);
    label->setWordWrap(true);
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(label);
    layout->addStretch();
}
