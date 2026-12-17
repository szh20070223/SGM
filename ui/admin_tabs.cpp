#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QTabWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "extra/backup.h"
#include "extra/import_export.h"
#include "extra/security.h"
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

// 多选行（批量操作）的账号 id 列表
std::vector<std::string> selected_ids(const QTableWidget* t) {
    std::vector<std::string> ids;
    if (t == nullptr || t->selectionModel() == nullptr) return ids;
    for (int r = 0; r < t->rowCount(); ++r) {
        if (!t->selectionModel()->isRowSelected(r, QModelIndex())) continue;
        if (const QTableWidgetItem* item = t->item(r, 0)) ids.push_back(item->text().toStdString());
    }
    return ids;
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
        if (i < 0 || i >= static_cast<int>(lines_.size())) return QString();
        return lines_[static_cast<std::size_t>(i)]->text().trimmed();
    }
    int combo(int i) const {
        if (i < 0 || i >= static_cast<int>(combos_.size())) return 0;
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
    stu_table_->setSelectionMode(QAbstractItemView::ExtendedSelection);   // 支持多选做批量操作
    auto* stu_btns = new QHBoxLayout;
    auto* b_new_s = new QPushButton(QStringLiteral("新建学生"), this);
    auto* b_edit_s = new QPushButton(QStringLiteral("编辑资料"), this);
    auto* b_move_s = new QPushButton(QStringLiteral("分班"), this);
    auto* b_pwd_s = new QPushButton(QStringLiteral("重置密码"), this);
    auto* b_dis_s = new QPushButton(QStringLiteral("禁用/启用"), this);
    auto* b_unlock_s = new QPushButton(QStringLiteral("解锁"), this);
    auto* b_del_s = new QPushButton(QStringLiteral("删除"), this);
    stu_btns->addWidget(b_new_s); stu_btns->addWidget(b_edit_s); stu_btns->addWidget(b_move_s);
    stu_btns->addWidget(b_pwd_s); stu_btns->addWidget(b_dis_s); stu_btns->addWidget(b_unlock_s);
    stu_btns->addWidget(b_del_s);
    stu_btns->addStretch();

    auto* stu_batch = new QHBoxLayout;
    auto* b_bdis_s = new QPushButton(QStringLiteral("批量禁用/启用"), this);
    auto* b_bpwd_s = new QPushButton(QStringLiteral("批量重置密码"), this);
    auto* b_bdel_s = new QPushButton(QStringLiteral("批量删除"), this);
    stu_batch->addWidget(b_bdis_s);
    stu_batch->addWidget(b_bpwd_s);
    stu_batch->addWidget(b_bdel_s);
    stu_batch->addStretch();

    auto* stu_layout = new QVBoxLayout(stu_page);
    stu_layout->addLayout(stu_btns);
    stu_layout->addLayout(stu_batch);
    stu_layout->addWidget(stu_table_, 1);

    connect(b_new_s, &QPushButton::clicked, this, [this] { add_student(); });
    connect(b_edit_s, &QPushButton::clicked, this, [this] { edit_student(); });
    connect(b_move_s, &QPushButton::clicked, this, [this] { move_student(); });
    connect(b_pwd_s, &QPushButton::clicked, this, [this] { reset_password(Role::Student); });
    connect(b_dis_s, &QPushButton::clicked, this, [this] { toggle_disabled(Role::Student); });
    connect(b_unlock_s, &QPushButton::clicked, this, [this] { unlock_account(Role::Student); });
    connect(b_del_s, &QPushButton::clicked, this, [this] { remove_student(); });
    connect(b_bdis_s, &QPushButton::clicked, this, [this] { batch_toggle_selected(Role::Student); });
    connect(b_bpwd_s, &QPushButton::clicked, this, [this] { batch_reset_selected(Role::Student); });
    connect(b_bdel_s, &QPushButton::clicked, this, [this] { batch_remove_selected(Role::Student); });

    // ---- 教师 ----
    auto* tch_page = new QWidget(this);
    tch_table_ = make_table({"工号", "姓名", "任教班级", "任教科目", "状态"}, tch_page);
    tch_table_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    auto* tch_btns = new QHBoxLayout;
    auto* b_new_t = new QPushButton(QStringLiteral("新建教师"), this);
    auto* b_edit_t = new QPushButton(QStringLiteral("编辑姓名"), this);
    auto* b_subj_t = new QPushButton(QStringLiteral("任教科目"), this);
    auto* b_cls_t = new QPushButton(QStringLiteral("任教班级"), this);
    auto* b_pwd_t = new QPushButton(QStringLiteral("重置密码"), this);
    auto* b_dis_t = new QPushButton(QStringLiteral("禁用/启用"), this);
    auto* b_unlock_t = new QPushButton(QStringLiteral("解锁"), this);
    auto* b_del_t = new QPushButton(QStringLiteral("删除"), this);
    tch_btns->addWidget(b_new_t); tch_btns->addWidget(b_edit_t); tch_btns->addWidget(b_subj_t);
    tch_btns->addWidget(b_cls_t); tch_btns->addWidget(b_pwd_t); tch_btns->addWidget(b_dis_t);
    tch_btns->addWidget(b_unlock_t); tch_btns->addWidget(b_del_t); tch_btns->addStretch();

    auto* tch_batch = new QHBoxLayout;
    auto* b_bnew_t = new QPushButton(QStringLiteral("批量新建教师…"), this);
    auto* b_bdis_t = new QPushButton(QStringLiteral("批量禁用/启用"), this);
    auto* b_bpwd_t = new QPushButton(QStringLiteral("批量重置密码"), this);
    auto* b_bdel_t = new QPushButton(QStringLiteral("批量删除"), this);
    tch_batch->addWidget(b_bnew_t);
    tch_batch->addWidget(b_bdis_t);
    tch_batch->addWidget(b_bpwd_t);
    tch_batch->addWidget(b_bdel_t);
    tch_batch->addStretch();

    auto* tch_layout = new QVBoxLayout(tch_page);
    tch_layout->addLayout(tch_btns);
    tch_layout->addLayout(tch_batch);
    tch_layout->addWidget(tch_table_, 1);

    connect(b_new_t, &QPushButton::clicked, this, [this] { add_teacher(); });
    connect(b_edit_t, &QPushButton::clicked, this, [this] { edit_teacher(); });
    connect(b_subj_t, &QPushButton::clicked, this, [this] { set_teacher_subjects(); });
    connect(b_cls_t, &QPushButton::clicked, this, [this] { set_teacher_classes(); });
    connect(b_pwd_t, &QPushButton::clicked, this, [this] { reset_password(Role::Teacher); });
    connect(b_dis_t, &QPushButton::clicked, this, [this] { toggle_disabled(Role::Teacher); });
    connect(b_unlock_t, &QPushButton::clicked, this, [this] { unlock_account(Role::Teacher); });
    connect(b_del_t, &QPushButton::clicked, this, [this] { remove_teacher(); });
    connect(b_bnew_t, &QPushButton::clicked, this, [this] { batch_add_teachers(); });
    connect(b_bdis_t, &QPushButton::clicked, this, [this] { batch_toggle_selected(Role::Teacher); });
    connect(b_bpwd_t, &QPushButton::clicked, this, [this] { batch_reset_selected(Role::Teacher); });
    connect(b_bdel_t, &QPushButton::clicked, this, [this] { batch_remove_selected(Role::Teacher); });

    // ---- 管理员 ----
    auto* adm_page = new QWidget(this);
    adm_table_ = make_table({"账号", "姓名", "状态"}, adm_page);
    auto* adm_btns = new QHBoxLayout;
    auto* b_new_a = new QPushButton(QStringLiteral("新建管理员"), this);
    auto* b_pwd_a = new QPushButton(QStringLiteral("重置密码"), this);
    auto* b_dis_a = new QPushButton(QStringLiteral("禁用/启用"), this);
    auto* b_unlock_a = new QPushButton(QStringLiteral("解锁"), this);
    auto* b_del_a = new QPushButton(QStringLiteral("删除"), this);
    adm_btns->addWidget(b_new_a); adm_btns->addWidget(b_pwd_a);
    adm_btns->addWidget(b_dis_a); adm_btns->addWidget(b_unlock_a);
    adm_btns->addWidget(b_del_a); adm_btns->addStretch();
    auto* adm_layout = new QVBoxLayout(adm_page);
    adm_layout->addLayout(adm_btns);
    adm_layout->addWidget(adm_table_, 1);

    connect(b_new_a, &QPushButton::clicked, this, [this] { add_admin(); });
    connect(b_pwd_a, &QPushButton::clicked, this, [this] { reset_password(Role::Admin); });
    connect(b_dis_a, &QPushButton::clicked, this, [this] { toggle_disabled(Role::Admin); });
    connect(b_unlock_a, &QPushButton::clicked, this, [this] { unlock_account(Role::Admin); });
    connect(b_del_a, &QPushButton::clicked, this, [this] { remove_admin(); });

    inner_->addTab(stu_page, QStringLiteral("学生"));
    inner_->addTab(tch_page, QStringLiteral("教师"));
    inner_->addTab(adm_page, QStringLiteral("管理员"));

    auto* top = new QHBoxLayout;
    auto* b_reset_all = new QPushButton(QStringLiteral("批量重置密码（按范围）…"), this);
    top->addWidget(b_reset_all);
    top->addStretch();

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(top);
    layout->addWidget(inner_, 1);
    connect(b_reset_all, &QPushButton::clicked, this, [this] { batch_reset_all(); });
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
        set_cell(stu_table_, row, 6, p->acc.locked ? QStringLiteral("已锁定")
                                                    : (p->acc.disabled ? QStringLiteral("已禁用")
                                                                       : QStringLiteral("正常")));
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
        set_cell(tch_table_, row, 4, p->acc.locked ? QStringLiteral("已锁定")
                                                    : (p->acc.disabled ? QStringLiteral("已禁用")
                                                                       : QStringLiteral("正常")));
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
        set_cell(adm_table_, row, 2, p->acc.locked ? QStringLiteral("已锁定")
                                                    : (p->acc.disabled ? QStringLiteral("已禁用")
                                                                       : QStringLiteral("正常")));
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
    dlg.add_line(QStringLiteral("初始密码"), QStringLiteral("Student123"));
    dlg.finish();
    if (dlg.exec() != QDialog::Accepted) return;

    auto s = std::make_unique<Student>();
    s->acc.id = ss(dlg.line(0));
    s->acc.name = ss(dlg.line(1));
    s->gender = ss(dlg.line(2));
    s->grade = ss(dlg.line(3));
    const int ci = dlg.combo(0);                 // combos_ 里只有"班级"这一个下拉框
    if (ci >= 1) s->class_id = sys_.classes()[static_cast<std::size_t>(ci - 1)].class_id;
    s->phone = ss(dlg.line(4));                  // lines_ 里没有下拉框，行号是连续的
    s->acc.pwd = ss(dlg.line(5));
    if (const std::string policy = extra::PasswordPolicy::validate(s->acc.pwd); !policy.empty()) {
        QMessageBox::warning(this, QStringLiteral("密码不符合要求"), qs(policy));
        return;
    }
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
    dlg.add_line(QStringLiteral("初始密码"), QStringLiteral("Teacher123"));
    dlg.add_line(QStringLiteral("任教科目"), QStringLiteral("（逗号分隔，可空）"));
    dlg.finish();
    if (dlg.exec() != QDialog::Accepted) return;

    auto t = std::make_unique<Teacher>();
    t->acc.id = ss(dlg.line(0));
    t->acc.name = ss(dlg.line(1));
    t->acc.pwd = ss(dlg.line(2));
    t->subjects = parse_list(dlg.line(3));
    if (const std::string policy = extra::PasswordPolicy::validate(t->acc.pwd); !policy.empty()) {
        QMessageBox::warning(this, QStringLiteral("密码不符合要求"), qs(policy));
        return;
    }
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
    dlg.add_line(QStringLiteral("初始密码"), QStringLiteral("Admin123"));
    dlg.finish();
    if (dlg.exec() != QDialog::Accepted) return;

    auto a = std::make_unique<Admin>();
    a->acc.id = ss(dlg.line(0));
    a->acc.name = ss(dlg.line(1));
    a->acc.pwd = ss(dlg.line(2));
    if (const std::string policy = extra::PasswordPolicy::validate(a->acc.pwd); !policy.empty()) {
        QMessageBox::warning(this, QStringLiteral("密码不符合要求"), qs(policy));
        return;
    }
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
    const std::string policy = extra::PasswordPolicy::validate(ss(pwd));
    if (!policy.empty()) {
        QMessageBox::information(this, QStringLiteral("密码不符合要求"), qs(policy));
        return;
    }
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

void AdminAccountsTab::unlock_account(Role role) {
    QTableWidget* table = role == Role::Student ? stu_table_
                        : role == Role::Teacher ? tch_table_ : adm_table_;
    const std::string id = selected_id(table);
    if (id.empty()) { QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请先选择账号。")); return; }
    log_admin(sys_, admin_id_, "unlock_account", "解锁账号: " + id);
    if (sys_.unlock_account(role, id))
        QMessageBox::information(this, QStringLiteral("成功"),
                                 QStringLiteral("账号 %1 已解锁（失败次数清零）。").arg(qs(id)));
    else
        QMessageBox::warning(this, QStringLiteral("失败"), QStringLiteral("账号不存在。"));
    refresh();
}

// ---- 批量账号操作（学生 / 教师，多选行）----
void AdminAccountsTab::batch_toggle_selected(Role role) {
    QTableWidget* table = role == Role::Student ? stu_table_ : tch_table_;
    const std::vector<std::string> ids = selected_ids(table);
    if (ids.empty()) {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("请先按住 Ctrl / Shift 多选要操作的账号。"));
        return;
    }
    bool ok = false;
    const QString op = QInputDialog::getItem(this, QStringLiteral("批量禁用/启用"),
                                             QStringLiteral("操作："),
                                             {QStringLiteral("禁用"), QStringLiteral("启用")},
                                             0, false, &ok);
    if (!ok) return;
    const bool disable = (op == QStringLiteral("禁用"));
    int n = 0;
    for (const auto& id : ids)
        if (sys_.set_disabled(role, id, disable)) ++n;
    log_admin(sys_, admin_id_, disable ? "batch_disable" : "batch_enable",
              std::string(disable ? "批量禁用" : "批量启用") +
                  (role == Role::Student ? "学生账号 " : "教师账号 ") + std::to_string(n) + " 个");
    sys_.save();
    QMessageBox::information(this, QStringLiteral("完成"),
                             QStringLiteral("已%1 %2 个账号。")
                                 .arg(disable ? QStringLiteral("禁用") : QStringLiteral("启用"))
                                 .arg(n));
    refresh();
}

void AdminAccountsTab::batch_remove_selected(Role role) {
    QTableWidget* table = role == Role::Student ? stu_table_ : tch_table_;
    const std::vector<std::string> ids = selected_ids(table);
    if (ids.empty()) {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("请先按住 Ctrl / Shift 多选要操作的账号。"));
        return;
    }
    if (QMessageBox::question(this, QStringLiteral("确认批量删除"),
                              QStringLiteral("确定删除选中的 %1 个%2账号吗？此操作不可恢复。")
                                  .arg(ids.size())
                                  .arg(role == Role::Student ? QStringLiteral("学生")
                                                             : QStringLiteral("教师")),
                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;
    int n = 0;
    for (const auto& id : ids) {
        const bool removed = role == Role::Student ? sys_.remove_student(id)
                                                   : sys_.remove_teacher(id);
        if (removed) ++n;
    }
    log_admin(sys_, admin_id_, "batch_remove",
              std::string(role == Role::Student ? "批量删除学生账号 " : "批量删除教师账号 ") +
                  std::to_string(n) + " 个");
    sys_.save();
    QMessageBox::information(this, QStringLiteral("完成"), QStringLiteral("已删除 %1 个账号。").arg(n));
    refresh();
}

void AdminAccountsTab::batch_reset_selected(Role role) {
    QTableWidget* table = role == Role::Student ? stu_table_ : tch_table_;
    const std::vector<std::string> ids = selected_ids(table);
    if (ids.empty()) {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("请先按住 Ctrl / Shift 多选要操作的账号。"));
        return;
    }
    bool ok = false;
    const QString pwd = QInputDialog::getText(this, QStringLiteral("批量重置密码"),
                                              QStringLiteral("选中账号的新密码（≥8 位，含字母和数字）："),
                                              QLineEdit::Password, QString(), &ok);
    if (!ok) return;
    const std::string policy = extra::PasswordPolicy::validate(ss(pwd));
    if (!policy.empty()) {
        QMessageBox::information(this, QStringLiteral("密码不符合要求"), qs(policy));
        return;
    }
    int n = 0;
    for (const auto& id : ids)
        if (sys_.reset_password(role, id, ss(pwd))) ++n;
    log_admin(sys_, admin_id_, "batch_reset_passwords",
              std::string(role == Role::Student ? "批量重置学生密码 " : "批量重置教师密码 ") +
                  std::to_string(n) + " 个账号");
    sys_.save();
    QMessageBox::information(this, QStringLiteral("完成"),
                             QStringLiteral("已重置 %1 个账号的密码。").arg(n));
    refresh();
}

void AdminAccountsTab::batch_reset_all() {
    bool ok = false;
    const QString scope = QInputDialog::getItem(
        this, QStringLiteral("批量重置密码"), QStringLiteral("范围："),
        {QStringLiteral("全部学生"), QStringLiteral("全部教师"), QStringLiteral("全部管理员"),
         QStringLiteral("全部用户")},
        0, false, &ok);
    if (!ok) return;
    const QString pwd = QInputDialog::getText(this, QStringLiteral("批量重置密码"),
                                              QStringLiteral("新密码（≥8 位，含字母和数字）："),
                                              QLineEdit::Password, QString(), &ok);
    if (!ok) return;
    const std::string policy = extra::PasswordPolicy::validate(ss(pwd));
    if (!policy.empty()) {
        QMessageBox::information(this, QStringLiteral("密码不符合要求"), qs(policy));
        return;
    }
    std::vector<std::pair<Role, std::string>> targets;
    const bool all_stu = (scope == QStringLiteral("全部学生") || scope == QStringLiteral("全部用户"));
    const bool all_tch = (scope == QStringLiteral("全部教师") || scope == QStringLiteral("全部用户"));
    const bool all_adm = (scope == QStringLiteral("全部管理员") || scope == QStringLiteral("全部用户"));
    if (all_stu)
        for (const auto& s : sys_.all_students())
            if (s) targets.emplace_back(Role::Student, s->acc.id);
    if (all_tch)
        for (const auto& t : sys_.all_teachers())
            if (t) targets.emplace_back(Role::Teacher, t->acc.id);
    if (all_adm)
        for (const auto& a : sys_.all_admins())
            if (a) targets.emplace_back(Role::Admin, a->acc.id);
    if (targets.empty()) {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("该范围内没有账号。"));
        return;
    }
    if (QMessageBox::question(this, QStringLiteral("确认批量重置"),
                              QStringLiteral("将为「%1」共 %2 个账号重置密码，继续？")
                                  .arg(scope)
                                  .arg(targets.size()),
                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;
    int n = 0;
    for (const auto& target : targets)
        if (sys_.reset_password(target.first, target.second, ss(pwd))) ++n;
    log_admin(sys_, admin_id_, "batch_reset_passwords",
              "批量重置密码（" + ss(scope) + "）：" + std::to_string(n) + " 个账号");
    sys_.save();
    QMessageBox::information(this, QStringLiteral("完成"),
                             QStringLiteral("已重置 %1 个账号的密码。").arg(n));
    refresh();
}

void AdminAccountsTab::batch_add_teachers() {
    bool ok = false;
    const QString text = QInputDialog::getMultiLineText(
        this, QStringLiteral("批量新建教师"),
        QStringLiteral("每行一个：工号,姓名,初始密码[,任教科目(用 / 分隔)]\n"
                       "可用 # 注释；任教班级请在列表里选中后用【任教班级】分配。"),
        QString(), &ok);
    if (!ok || text.trimmed().isEmpty()) return;
    int added = 0;
    int failed = 0;
    QStringList errors;
    for (const QString& raw : text.split('\n')) {
        const QString line = raw.trimmed();
        if (line.isEmpty() || line.startsWith('#') ) continue;
        const QStringList cells = line.split(',');
        if (cells.size() < 3) {
            ++failed;
            errors << QStringLiteral("列数不足：") + line;
            continue;
        }
        const std::string id = ss(cells[0].trimmed());
        const std::string name = ss(cells[1].trimmed());
        const std::string pwd = ss(cells[2].trimmed());
        const std::string policy = extra::PasswordPolicy::validate(pwd);
        if (!policy.empty()) {
            ++failed;
            errors << QStringLiteral("密码不合格（%1）：%2").arg(qs(policy), line);
            continue;
        }
        auto t = std::make_unique<Teacher>();
        t->acc.id = id;
        t->acc.name = name;
        t->acc.pwd = pwd;
        if (cells.size() >= 4) {
            const QStringList subs = cells[3].split('/', Qt::SkipEmptyParts);
            for (const QString& subj : subs)
                if (!subj.trimmed().isEmpty()) t->subjects.push_back(ss(subj.trimmed()));
        }
        if (sys_.add_teacher(std::move(t))) ++added;
        else {
            ++failed;
            errors << QStringLiteral("工号为空/重复或姓名非法：") + line;
        }
    }
    if (added > 0) {
        log_admin(sys_, admin_id_, "batch_create_teachers",
                  "批量新建教师：" + std::to_string(added) + " 个");
        sys_.save();
    }
    QString msg = QStringLiteral("批量新建完成：成功 %1 个，失败 %2 个。").arg(added).arg(failed);
    if (!errors.isEmpty()) msg += QStringLiteral("\n") + errors.join(QStringLiteral("\n"));
    if (added > 0) msg += QStringLiteral("\n提示：请到【任教班级】为教师分配班级，否则教师登录后看不到任何班级。");
    QMessageBox::information(this, QStringLiteral("批量新建教师"), msg.left(2000));
    reload_teachers();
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
    const int ti = dlg.combo(0);                 // combos_ 里只有"班主任"这一个下拉框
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
    const int ti = dlg.combo(0);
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
AdminLogTab::AdminLogTab(GradeSystem& sys, const std::string& admin_id, QWidget* parent)
    : RefreshableTab(parent), sys_(sys), admin_id_(admin_id) {
    table_ = make_table({"时间", "用户", "角色", "动作", "详情"}, this);
    auto* refresh_btn = new QPushButton(QStringLiteral("刷新"), this);
    auto* clear_btn = new QPushButton(QStringLiteral("清空日志"), this);
    auto* top = new QHBoxLayout;
    top->addWidget(new QLabel(QStringLiteral("最近 300 条（最新在前）"), this));
    top->addStretch();
    top->addWidget(refresh_btn);
    top->addWidget(clear_btn);
    auto* layout = new QVBoxLayout(this);
    layout->addLayout(top);
    layout->addWidget(table_, 1);
    connect(refresh_btn, &QPushButton::clicked, this, [this] { refresh(); });
    connect(clear_btn, &QPushButton::clicked, this, [this] { clear_logs(); });
    refresh();
}

void AdminLogTab::clear_logs() {
    if (QMessageBox::question(this, QStringLiteral("确认清空"),
                              QStringLiteral("确定清空全部操作日志吗？（会保留一条本次清空的记录）"))
        != QMessageBox::Yes) return;
    if (!sys_.clear_logs()) {
        QMessageBox::warning(this, QStringLiteral("失败"), QStringLiteral("清空日志失败（数据文件不可写？）。"));
        return;
    }
    // core 的 clear_logs 不自动写日志，这里补一条审计记录
    sys_.append_log(admin_id_, "管理员", "clear_logs", "清空全部操作日志（保留本条记录）");
    sys_.save();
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
//  管理员：导入导出（接入 C 的 DataImporter / DataExporter）
// ============================================================
AdminImportTab::AdminImportTab(GradeSystem& sys, const std::string& admin_id, QWidget* parent)
    : RefreshableTab(parent), sys_(sys), admin_id_(admin_id) {
    auto* import_box = new QGroupBox(QStringLiteral("导入（TXT / CSV，UTF-8；列格式见导入模板）"), this);
    auto* import_layout = new QVBoxLayout(import_box);
    auto* import_top = new QHBoxLayout;
    auto* skip_bad = new QCheckBox(QStringLiteral("跳过坏行（不勾选 = 全或无）"), import_box);
    auto* b_imp_stu = new QPushButton(QStringLiteral("导入学生…"), import_box);
    auto* b_imp_tch = new QPushButton(QStringLiteral("导入教师…"), import_box);
    auto* b_imp_sco = new QPushButton(QStringLiteral("导入成绩…"), import_box);
    import_top->addWidget(skip_bad);
    import_top->addWidget(b_imp_stu);
    import_top->addWidget(b_imp_tch);
    import_top->addWidget(b_imp_sco);
    import_top->addStretch();
    import_layout->addLayout(import_top);

    auto* export_box = new QGroupBox(QStringLiteral("导出 / 模板（写入 exports/）"), this);
    auto* export_layout = new QVBoxLayout(export_box);
    auto* row1 = new QHBoxLayout;
    class_combo_ = new QComboBox(export_box);
    exam_combo_ = new QComboBox(export_box);
    row1->addWidget(new QLabel(QStringLiteral("班级："), export_box));
    row1->addWidget(class_combo_);
    row1->addWidget(new QLabel(QStringLiteral("考试："), export_box));
    row1->addWidget(exam_combo_);
    row1->addStretch();
    export_layout->addLayout(row1);

    auto* row2 = new QHBoxLayout;
    kind_combo_ = new QComboBox(export_box);
    kind_combo_->addItem(QStringLiteral("总分"), 0);
    kind_combo_->addItem(QStringLiteral("平均分"), 1);
    kind_combo_->addItem(QStringLiteral("单科"), 2);
    subject_combo_ = new QComboBox(export_box);
    order_combo_ = new QComboBox(export_box);
    order_combo_->addItem(QStringLiteral("降序"), 1);
    order_combo_->addItem(QStringLiteral("升序"), 0);
    row2->addWidget(new QLabel(QStringLiteral("排名口径："), export_box));
    row2->addWidget(kind_combo_);
    row2->addWidget(new QLabel(QStringLiteral("科目："), export_box));
    row2->addWidget(subject_combo_);
    row2->addWidget(new QLabel(QStringLiteral("顺序："), export_box));
    row2->addWidget(order_combo_);
    row2->addStretch();
    export_layout->addLayout(row2);

    auto* row3 = new QHBoxLayout;
    auto* b_exp_stu = new QPushButton(QStringLiteral("导出学生名单"), export_box);
    auto* b_exp_sco = new QPushButton(QStringLiteral("导出成绩单"), export_box);
    auto* b_exp_rank = new QPushButton(QStringLiteral("导出排名"), export_box);
    auto* b_exp_stats = new QPushButton(QStringLiteral("导出统计"), export_box);
    auto* b_exp_logs = new QPushButton(QStringLiteral("导出操作日志"), export_box);
    row3->addWidget(b_exp_stu);
    row3->addWidget(b_exp_sco);
    row3->addWidget(b_exp_rank);
    row3->addWidget(b_exp_stats);
    row3->addWidget(b_exp_logs);
    row3->addStretch();
    export_layout->addLayout(row3);

    auto* row4 = new QHBoxLayout;
    auto* b_tpl_stu = new QPushButton(QStringLiteral("生成学生导入模板"), export_box);
    auto* b_tpl_tch = new QPushButton(QStringLiteral("生成教师导入模板"), export_box);
    auto* b_tpl_sco = new QPushButton(QStringLiteral("生成成绩导入模板"), export_box);
    row4->addWidget(b_tpl_stu);
    row4->addWidget(b_tpl_tch);
    row4->addWidget(b_tpl_sco);
    row4->addStretch();
    export_layout->addLayout(row4);

    result_ = new QLabel(this);
    result_->setWordWrap(true);
    report_ = new QPlainTextEdit(this);
    report_->setReadOnly(true);
    report_->setPlaceholderText(QStringLiteral("导入报告 / 逐行错误会显示在这里"));

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(import_box);
    layout->addWidget(export_box);
    layout->addWidget(result_);
    layout->addWidget(report_, 1);

    connect(b_imp_stu, &QPushButton::clicked, this,
            [this, skip_bad] { do_import(0, skip_bad->isChecked()); });
    connect(b_imp_tch, &QPushButton::clicked, this,
            [this, skip_bad] { do_import(1, skip_bad->isChecked()); });
    connect(b_imp_sco, &QPushButton::clicked, this,
            [this, skip_bad] { do_import(2, skip_bad->isChecked()); });
    connect(class_combo_, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this](int) { reload_exams(); });
    connect(kind_combo_, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this](int) { subject_combo_->setEnabled(kind_combo_->currentData().toInt() == 2); });
    connect(b_exp_stu, &QPushButton::clicked, this, [this] {
        const extra::DataExporter ex;
        const extra::ExportResult r = ex.export_students(sys_, combo_key(class_combo_));
        show_export(QStringLiteral("export_students"), r.path, r.ok, r.error);
    });
    connect(b_exp_sco, &QPushButton::clicked, this, [this] {
        const extra::DataExporter ex;
        const extra::ExportResult r =
            ex.export_scores(sys_, combo_key(class_combo_), combo_key(exam_combo_));
        show_export(QStringLiteral("export_scores"), r.path, r.ok, r.error);
    });
    connect(b_exp_rank, &QPushButton::clicked, this, [this] {
        const extra::DataExporter ex;
        const extra::RankingKind kind =
            static_cast<extra::RankingKind>(kind_combo_->currentData().toInt());
        const extra::ExportResult r =
            ex.export_ranking(sys_, combo_key(class_combo_), combo_key(exam_combo_), kind,
                              combo_key(subject_combo_), order_combo_->currentData().toInt() == 1);
        show_export(QStringLiteral("export_ranking"), r.path, r.ok, r.error);
    });
    connect(b_exp_stats, &QPushButton::clicked, this, [this] {
        const extra::DataExporter ex;
        const extra::ExportResult r =
            ex.export_statistics(sys_, combo_key(class_combo_), combo_key(exam_combo_));
        show_export(QStringLiteral("export_statistics"), r.path, r.ok, r.error);
    });
    connect(b_exp_logs, &QPushButton::clicked, this, [this] {
        const extra::DataExporter ex;
        const extra::ExportResult r = ex.export_logs(sys_.logs(), "操作日志");
        show_export(QStringLiteral("export_logs"), r.path, r.ok, r.error);
    });
    connect(b_tpl_stu, &QPushButton::clicked, this, [this] {
        const extra::DataExporter ex;
        const extra::ExportResult r = ex.write_student_template();
        show_export(QStringLiteral("write_student_template"), r.path, r.ok, r.error);
    });
    connect(b_tpl_tch, &QPushButton::clicked, this, [this] {
        const extra::DataExporter ex;
        const extra::ExportResult r = ex.write_teacher_template();
        show_export(QStringLiteral("write_teacher_template"), r.path, r.ok, r.error);
    });
    connect(b_tpl_sco, &QPushButton::clicked, this, [this] {
        const extra::DataExporter ex;
        const extra::ExportResult r = ex.write_score_template();
        show_export(QStringLiteral("write_score_template"), r.path, r.ok, r.error);
    });
    refresh();
}

void AdminImportTab::refresh() {
    const std::string keep = combo_key(class_combo_);
    {
        QSignalBlocker blocker(class_combo_);
        class_combo_->clear();
        class_combo_->addItem(QStringLiteral("全校"), QString());
        for (const auto& c : sys_.classes())
            class_combo_->addItem(qs(class_label(sys_, c.class_id)), qs(c.class_id));
        const int idx = class_combo_->findData(qs(keep));
        if (idx >= 0) class_combo_->setCurrentIndex(idx);
        else class_combo_->setCurrentIndex(0);
    }
    reload_exams();
}

void AdminImportTab::reload_exams() {
    const std::string cid = combo_key(class_combo_);
    const std::vector<Student*> sts = students_in_class(sys_, cid);
    {
        const std::string keep = combo_key(exam_combo_);
        QSignalBlocker blocker(exam_combo_);
        exam_combo_->clear();
        for (const auto& name : collect_exam_names(sts))
            exam_combo_->addItem(qs(name), qs(name));
        const int idx = exam_combo_->findData(qs(keep));
        if (idx >= 0) exam_combo_->setCurrentIndex(idx);
        else exam_combo_->setCurrentIndex(exam_combo_->count() > 0 ? 0 : -1);
    }
    {
        const std::string exam = combo_key(exam_combo_);
        const std::string keep = combo_key(subject_combo_);
        QSignalBlocker blocker(subject_combo_);
        subject_combo_->clear();
        for (const auto& subject : subjects_in_exam(sts, exam))
            subject_combo_->addItem(qs(subject), qs(subject));
        const int idx = subject_combo_->findData(qs(keep));
        if (idx >= 0) subject_combo_->setCurrentIndex(idx);
        else subject_combo_->setCurrentIndex(subject_combo_->count() > 0 ? 0 : -1);
    }
    subject_combo_->setEnabled(kind_combo_->currentData().toInt() == 2);
}

void AdminImportTab::do_import(int kind, bool skip_bad) {
    const QString what = kind == 2 ? QStringLiteral("成绩") : kind == 1 ? QStringLiteral("教师")
                                                                       : QStringLiteral("学生");
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("导入%1文件").arg(what), QString(),
        QStringLiteral("文本文件 (*.txt *.csv);;所有文件 (*)"));
    if (path.isEmpty()) return;

    extra::DataImporter importer;
    const extra::ImportReport r =
        kind == 2 ? importer.import_scores(sys_, ss(path), skip_bad)
      : kind == 1 ? importer.import_teachers(sys_, ss(path), skip_bad)
                  : importer.import_students(sys_, ss(path), skip_bad);
    if (!admin_id_.empty() && r.imported > 0) {
        const char* action = kind == 2 ? "import_scores"
                           : kind == 1 ? "import_teachers"
                                       : "import_students";
        const char* desc = kind == 2 ? "批量导入成绩："
                         : kind == 1 ? "批量导入教师："
                                     : "批量导入学生：";
        sys_.append_log(admin_id_, "管理员", action,
                        std::string(desc) + ss(path) + " → 写入 " +
                            std::to_string(r.imported) + " 行");
        sys_.save();
    }
    report_->setPlainText(qs(r.summary()));
    result_->setText(r.ok() ? QStringLiteral("导入完成：写入 %1 行").arg(r.imported)
                            : QStringLiteral("导入未全部成功：写入 %1 行，坏行 %2 行")
                                  .arg(r.imported)
                                  .arg(r.bad_rows));
    refresh();
}

void AdminImportTab::show_export(const QString& action, const std::string& path, bool ok,
                                 const std::string& error) {
    if (ok) {
        result_->setText(QStringLiteral("导出成功：%1").arg(qs(path)));
        if (!admin_id_.empty()) {
            sys_.append_log(admin_id_, "管理员", ss(action), "导出：" + path);
            sys_.save();
        }
    } else {
        result_->setText(QStringLiteral("导出失败：%1").arg(qs(error)));
    }
}

// ============================================================
//  管理员 · 成绩管理（查询 / 录入 / 修改 + 班级成绩单）
// ============================================================
AdminScoresTab::AdminScoresTab(GradeSystem& sys, const std::string& admin_id, QWidget* parent)
    : RefreshableTab(parent), sys_(sys), admin_id_(admin_id) {
    auto* inner = new QTabWidget(this);

    // ---- 学生成绩查询 / 录入 ----
    auto* query_page = new QWidget(this);
    auto* top = new QHBoxLayout;
    stu_class_combo_ = new QComboBox(query_page);
    stu_combo_ = new QComboBox(query_page);
    top->addWidget(new QLabel(QStringLiteral("班级："), query_page));
    top->addWidget(stu_class_combo_);
    top->addWidget(new QLabel(QStringLiteral("学生："), query_page));
    top->addWidget(stu_combo_);
    top->addStretch();

    stu_table_ = make_table({"考试", "日期", "科目", "分数"}, query_page);

    auto* edit_row = new QHBoxLayout;
    exam_combo_ = new QComboBox(query_page);
    exam_combo_->setEditable(true);
    subject_combo_ = new QComboBox(query_page);
    subject_combo_->setEditable(true);
    score_ = new QDoubleSpinBox(query_page);
    score_->setRange(0.0, 100.0);
    score_->setDecimals(1);
    score_->setSingleStep(1.0);
    score_->setSuffix(QStringLiteral(" 分"));
    auto* b_save = new QPushButton(QStringLiteral("录入 / 修改成绩"), query_page);
    edit_row->addWidget(new QLabel(QStringLiteral("考试："), query_page));
    edit_row->addWidget(exam_combo_);
    edit_row->addWidget(new QLabel(QStringLiteral("科目："), query_page));
    edit_row->addWidget(subject_combo_);
    edit_row->addWidget(new QLabel(QStringLiteral("分数："), query_page));
    edit_row->addWidget(score_);
    edit_row->addWidget(b_save);
    edit_row->addStretch();

    msg_ = new QLabel(query_page);
    msg_->setWordWrap(true);

    auto* query_layout = new QVBoxLayout(query_page);
    query_layout->addLayout(top);
    query_layout->addWidget(stu_table_, 1);
    query_layout->addLayout(edit_row);
    query_layout->addWidget(msg_);

    // ---- 班级成绩单 ----
    auto* sheet_page = new QWidget(this);
    auto* sheet_top = new QHBoxLayout;
    sheet_class_combo_ = new QComboBox(sheet_page);
    sheet_exam_combo_ = new QComboBox(sheet_page);
    auto* b_sheet_refresh = new QPushButton(QStringLiteral("刷新"), sheet_page);
    sheet_top->addWidget(new QLabel(QStringLiteral("班级："), sheet_page));
    sheet_top->addWidget(sheet_class_combo_);
    sheet_top->addWidget(new QLabel(QStringLiteral("考试："), sheet_page));
    sheet_top->addWidget(sheet_exam_combo_);
    sheet_top->addWidget(b_sheet_refresh);
    sheet_top->addStretch();
    sheet_view_ = new QPlainTextEdit(sheet_page);
    sheet_view_->setReadOnly(true);
    auto* sheet_layout = new QVBoxLayout(sheet_page);
    sheet_layout->addLayout(sheet_top);
    sheet_layout->addWidget(sheet_view_, 1);

    inner->addTab(query_page, QStringLiteral("学生成绩 / 录入"));
    inner->addTab(sheet_page, QStringLiteral("班级成绩单"));
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(inner, 1);

    connect(stu_class_combo_, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this](int) {
                reload_students();
                reload_student_records();
            });
    connect(stu_combo_, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this](int) { reload_student_records(); });
    connect(b_save, &QPushButton::clicked, this, [this] { save_score(); });
    connect(sheet_class_combo_, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this](int) { refresh(); });
    connect(sheet_exam_combo_, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this](int) { sheet_refresh(); });
    connect(b_sheet_refresh, &QPushButton::clicked, this, [this] { sheet_refresh(); });
    refresh();
}

void AdminScoresTab::refresh() {
    const std::string keep_q_cls = combo_key(stu_class_combo_);
    const std::string keep_s_cls = combo_key(sheet_class_combo_);
    const std::string keep_s_exam = combo_key(sheet_exam_combo_);
    {
        QSignalBlocker b1(stu_class_combo_);
        QSignalBlocker b2(sheet_class_combo_);
        stu_class_combo_->clear();
        sheet_class_combo_->clear();
        for (const auto& c : sys_.classes()) {
            const QString label = qs(class_label(sys_, c.class_id));
            stu_class_combo_->addItem(label, qs(c.class_id));
            sheet_class_combo_->addItem(label, qs(c.class_id));
        }
        int i = stu_class_combo_->findData(qs(keep_q_cls));
        stu_class_combo_->setCurrentIndex(i >= 0 ? i : (stu_class_combo_->count() > 0 ? 0 : -1));
        i = sheet_class_combo_->findData(qs(keep_s_cls));
        sheet_class_combo_->setCurrentIndex(i >= 0 ? i : (sheet_class_combo_->count() > 0 ? 0 : -1));
    }
    reload_students();
    reload_student_records();
    {
        const std::vector<Student*> sts = students_in_class(sys_, combo_key(sheet_class_combo_));
        QSignalBlocker blocker(sheet_exam_combo_);
        sheet_exam_combo_->clear();
        for (const auto& name : collect_exam_names(sts))
            sheet_exam_combo_->addItem(qs(name), qs(name));
        const int i = sheet_exam_combo_->findData(qs(keep_s_exam));
        sheet_exam_combo_->setCurrentIndex(i >= 0 ? i : (sheet_exam_combo_->count() > 0 ? 0 : -1));
    }
    sheet_refresh();
}

void AdminScoresTab::reload_students() {
    const std::string keep = combo_key(stu_combo_);
    const std::vector<Student*> sts = students_in_class(sys_, combo_key(stu_class_combo_));
    QSignalBlocker blocker(stu_combo_);
    stu_combo_->clear();
    for (const Student* s : sts)
        stu_combo_->addItem(qs(s->acc.id) + QStringLiteral("  ") + qs(s->acc.name), qs(s->acc.id));
    const int idx = stu_combo_->findData(qs(keep));
    stu_combo_->setCurrentIndex(idx >= 0 ? idx : (stu_combo_->count() > 0 ? 0 : -1));
}

void AdminScoresTab::reload_exam_choices() {
    const std::string cid = combo_key(stu_class_combo_);
    const std::vector<Student*> sts = students_in_class(sys_, cid);
    const std::vector<std::string> exams = collect_exam_names(sts);

    const std::string keep_exam = exam_combo_->currentText().toStdString();
    {
        QSignalBlocker blocker(exam_combo_);
        exam_combo_->clear();
        for (const auto& name : exams) exam_combo_->addItem(qs(name), qs(name));
        const int idx = exam_combo_->findText(qs(keep_exam));
        if (idx >= 0) exam_combo_->setCurrentIndex(idx);
        else if (exam_combo_->count() > 0) exam_combo_->setCurrentIndex(0);
        else if (!keep_exam.empty()) exam_combo_->setCurrentText(qs(keep_exam));
    }

    const std::string exam = exam_combo_->currentText().toStdString();
    std::vector<std::string> subjects = sys_.subjects();
    for (const auto& s : subjects_in_exam(sts, exam))
        if (std::find(subjects.begin(), subjects.end(), s) == subjects.end())
            subjects.push_back(s);
    const std::string keep_subject = subject_combo_->currentText().toStdString();
    {
        QSignalBlocker blocker(subject_combo_);
        subject_combo_->clear();
        for (const auto& s : subjects) subject_combo_->addItem(qs(s), qs(s));
        const int idx = subject_combo_->findText(qs(keep_subject));
        if (idx >= 0) subject_combo_->setCurrentIndex(idx);
        else if (subject_combo_->count() > 0) subject_combo_->setCurrentIndex(0);
        else if (!keep_subject.empty()) subject_combo_->setCurrentText(qs(keep_subject));
    }
}

void AdminScoresTab::reload_student_records() {
    const std::string sid = combo_key(stu_combo_);
    const Student* s = sys_.find_student(sid);
    stu_table_->setRowCount(0);
    if (s != nullptr) {
        int row = 0;
        for (const auto& exam : s->grades) {
            for (const auto& g : exam.grades) {
                stu_table_->insertRow(row);
                set_cell(stu_table_, row, 0, qs(exam.exam_name));
                set_cell(stu_table_, row, 1, qs(exam.date));
                set_cell(stu_table_, row, 2, qs(g.subject));
                set_cell(stu_table_, row, 3, qfmt(g.score));
                ++row;
            }
        }
    }
    reload_exam_choices();
    if (s == nullptr)
        msg_->setText(sid.empty() ? QStringLiteral("该班级还没有学生。") : QString());
    else if (s->grades.empty())
        msg_->setText(QStringLiteral("该学生还没有成绩记录，可在下方选择考试/科目录入。"));
    else
        msg_->setText(QString());
}

void AdminScoresTab::save_score() {
    const std::string sid = combo_key(stu_combo_);
    const QString exam = exam_combo_->currentText().trimmed();
    const QString subject = subject_combo_->currentText().trimmed();
    if (sid.empty()) { msg_->setText(QStringLiteral("请先选择学生。")); return; }
    if (exam.isEmpty() || subject.isEmpty()) {
        msg_->setText(QStringLiteral("考试名称和科目不能为空。"));
        return;
    }
    if (sys_.set_score(sid, ss(exam), ss(subject), score_->value())) {
        log_admin(sys_, admin_id_, "set_score",
                  "录入/修改成绩：" + sid + " ｜ " + ss(exam) + " ｜ " + ss(subject) +
                      " = " + qfmt(score_->value()).toStdString());
        sys_.save();
        msg_->setText(QStringLiteral("已保存：%1 ｜ %2 ｜ %3 = %4")
                          .arg(qs(sid), exam, subject, qfmt(score_->value())));
        reload_student_records();
    } else {
        msg_->setText(QStringLiteral("保存失败（学生不存在或分数不合法）。"));
    }
}

void AdminScoresTab::sheet_refresh() {
    const std::string cid = combo_key(sheet_class_combo_);
    const std::string exam = combo_key(sheet_exam_combo_);
    if (cid.empty()) {
        sheet_view_->setPlainText(QStringLiteral("还没有班级。"));
        return;
    }
    if (exam.empty()) {
        sheet_view_->setPlainText(QStringLiteral("该班级还没有考试数据。"));
        return;
    }
    sheet_view_->setPlainText(qs(extra::DataExporter::score_sheet_report(sys_, cid, exam)));
}

// ============================================================
//  管理员 · 数据备份与恢复（接入 C 的 BackupManager）
// ============================================================
AdminBackupTab::AdminBackupTab(GradeSystem& sys, const std::string& admin_id, QWidget* parent)
    : RefreshableTab(parent), sys_(sys), admin_id_(admin_id) {
    auto* info = new QLabel(
        QStringLiteral("备份会把 data/ 下所有 JSON 复制到 backups/<时间戳>/；"
                       "恢复前会自动再做一份 pre_restore 安全备份，恢复后需要重新登录。"),
        this);
    info->setWordWrap(true);

    auto* top = new QHBoxLayout;
    auto* b_create = new QPushButton(QStringLiteral("创建备份"), this);
    auto* b_refresh = new QPushButton(QStringLiteral("刷新"), this);
    auto* b_restore = new QPushButton(QStringLiteral("恢复选中的备份"), this);
    top->addWidget(b_create);
    top->addWidget(b_refresh);
    top->addWidget(b_restore);
    top->addStretch();

    list_ = new QListWidget(this);
    status_ = new QLabel(this);
    status_->setWordWrap(true);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(info);
    layout->addLayout(top);
    layout->addWidget(list_, 1);
    layout->addWidget(status_);

    connect(b_create, &QPushButton::clicked, this, [this] { create_backup(); });
    connect(b_refresh, &QPushButton::clicked, this, [this] { refresh(); });
    connect(b_restore, &QPushButton::clicked, this, [this] { restore_selected(); });
    refresh();
}

void AdminBackupTab::refresh() {
    extra::BackupManager backup;
    const std::vector<extra::BackupInfo> backups = backup.list_backups();
    list_->clear();
    backup_paths_.clear();
    for (const auto& b : backups) {
        list_->addItem(QStringLiteral("%1    （%2 个文件, %3 KB）")
                           .arg(qs(b.name))
                           .arg(b.json_files)
                           .arg((b.bytes + 1023) / 1024));
        backup_paths_.push_back(b.path);
    }
    status_->setText(QStringLiteral("共 %1 个备份（目录：%2）")
                         .arg(backups.size())
                         .arg(qs(backup.backup_root())));
}

void AdminBackupTab::create_backup() {
    extra::BackupManager backup;
    std::string error;
    const std::string path = backup.create_backup(sys_, error);
    if (path.empty()) {
        QMessageBox::warning(this, QStringLiteral("创建备份失败"),
                             qs(error.empty() ? std::string("未知错误") : error));
        return;
    }
    log_admin(sys_, admin_id_, "backup_data", "创建备份：" + path);
    sys_.save();
    QMessageBox::information(this, QStringLiteral("备份成功"),
                             QStringLiteral("已创建备份：\n%1").arg(qs(path)));
    refresh();
}

void AdminBackupTab::restore_selected() {
    const int row = list_->currentRow();
    if (row < 0 || static_cast<std::size_t>(row) >= backup_paths_.size()) {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请先选中一个备份。"));
        return;
    }
    const std::string path = backup_paths_[static_cast<std::size_t>(row)];
    if (QMessageBox::question(this, QStringLiteral("确认恢复"),
                              QStringLiteral("将用备份覆盖当前数据：\n%1\n\n恢复后需要重新登录，确定继续？")
                                  .arg(qs(path)),
                              QMessageBox::Yes | QMessageBox::No,
                              QMessageBox::No) != QMessageBox::Yes) {
        return;
    }
    extra::BackupManager backup;
    std::string error;
    const std::string safety = backup.create_backup(sys_, error, "pre_restore");
    if (safety.empty()) {
        QMessageBox::warning(this, QStringLiteral("恢复已取消"),
                             QStringLiteral("恢复前的安全备份创建失败，已取消。\n%1").arg(qs(error)));
        return;
    }
    if (!backup.restore_backup(sys_, path, error)) {
        QMessageBox::warning(this, QStringLiteral("恢复失败"), qs(error));
        return;
    }
    // 恢复后内存里的用户对象全部重建，当前会话的 User* 已失效：
    // 记录日志后立即关闭主窗口，让主循环回到登录界面。
    sys_.append_log(admin_id_, "管理员", "restore_data",
                    "从备份恢复：" + path + "（恢复前安全备份：" + safety + "）");
    sys_.save();
    QMessageBox::information(this, QStringLiteral("恢复成功"),
                             QStringLiteral("数据已恢复，请重新登录。"));
    if (QWidget* w = window()) w->close();
}
