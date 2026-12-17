#include <QColor>
#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QVBoxLayout>

#include "ranking.h"
#include "biz_common.h"
#include "extra/security.h"
#include "tabs.h"

RankingTab::RankingTab(GradeSystem& sys, bool teacher_mode, const Teacher* teacher,
                       Student* highlight, QWidget* parent)
    : RefreshableTab(parent), sys_(sys), teacher_mode_(teacher_mode),
      teacher_(teacher), highlight_(highlight) {
    auto* top = new QHBoxLayout;
    if (teacher_mode_) {
        top->addWidget(new QLabel(QStringLiteral("班级：")));
        class_combo_ = new QComboBox(this);
        top->addWidget(class_combo_);
    }
    top->addWidget(new QLabel(QStringLiteral("考试：")));
    exam_combo_ = new QComboBox(this);
    top->addWidget(exam_combo_);

    top->addWidget(new QLabel(QStringLiteral("口径：")));
    mode_combo_ = new QComboBox(this);
    mode_combo_->addItem(QStringLiteral("总分"), 0);
    mode_combo_->addItem(QStringLiteral("平均分"), 1);
    mode_combo_->addItem(QStringLiteral("单科"), 2);
    top->addWidget(mode_combo_);

    top->addWidget(new QLabel(QStringLiteral("科目：")));
    subject_combo_ = new QComboBox(this);
    top->addWidget(subject_combo_);

    top->addWidget(new QLabel(QStringLiteral("顺序：")));
    order_combo_ = new QComboBox(this);
    order_combo_->addItem(QStringLiteral("降序"), 1);
    order_combo_->addItem(QStringLiteral("升序"), 0);
    top->addWidget(order_combo_);
    top->addStretch();

    info_ = new QLabel(this);
    table_ = make_table({"名次", "学号", "姓名", "分数"}, this);
    // 学生端只展示名次，不显示其他同学的成绩列
    if (!teacher_mode_) table_->setColumnHidden(3, true);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(top);
    layout->addWidget(info_);
    layout->addWidget(table_, 1);

    if (class_combo_ != nullptr)
        connect(class_combo_, qOverload<int>(&QComboBox::currentIndexChanged), this,
                [this](int) {
                    reload_exams();
                    reload_subjects();
                    recompute();
                });
    connect(exam_combo_, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this](int) {
                reload_subjects();
                recompute();
            });
    connect(mode_combo_, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this](int) {
                subject_combo_->setEnabled(mode_combo_->currentData().toInt() == 2);
                recompute();
            });
    connect(subject_combo_, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this](int) { recompute(); });
    connect(order_combo_, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this](int) { recompute(); });

    refresh();
}

std::vector<Student*> RankingTab::scope_students() {
    if (teacher_mode_) {
        const std::string cid = combo_key(class_combo_);
        if (cid.empty()) return {};
        return students_in_class(sys_, cid);
    }
    if (highlight_ != nullptr && !highlight_->class_id.empty()) {
        std::vector<Student*> peers = sys_.students_of_class(highlight_->class_id);
        if (!peers.empty()) return peers;
    }
    std::vector<Student*> all;
    for (const auto& p : sys_.all_students())
        if (p) all.push_back(p.get());
    return all;
}

void RankingTab::reload_exams() {
    const std::string keep = combo_key(exam_combo_);
    const std::vector<Student*> sts = scope_students();
    QSignalBlocker blocker(exam_combo_);
    exam_combo_->clear();
    for (const auto& name : collect_exam_names(sts))
        exam_combo_->addItem(qs(name), qs(name));
    const int idx = exam_combo_->findData(qs(keep));
    if (idx >= 0) exam_combo_->setCurrentIndex(idx);
    else exam_combo_->setCurrentIndex(exam_combo_->count() > 0 ? 0 : -1);
}

void RankingTab::reload_subjects() {
    const std::string keep = combo_key(subject_combo_);
    const std::string exam = combo_key(exam_combo_);
    const std::vector<Student*> sts = scope_students();
    QSignalBlocker blocker(subject_combo_);
    subject_combo_->clear();
    for (const auto& subject : subjects_in_exam(sts, exam))
        subject_combo_->addItem(qs(subject), qs(subject));
    const int idx = subject_combo_->findData(qs(keep));
    if (idx >= 0) subject_combo_->setCurrentIndex(idx);
    else subject_combo_->setCurrentIndex(subject_combo_->count() > 0 ? 0 : -1);
    subject_combo_->setEnabled(mode_combo_->currentData().toInt() == 2);
}

void RankingTab::refresh() {
    if (teacher_mode_ && class_combo_ != nullptr && teacher_ != nullptr)
        fill_class_combo(class_combo_, sys_, teacher_);
    reload_exams();
    reload_subjects();
    recompute();
}

void RankingTab::recompute() {
    table_->setRowCount(0);
    const std::vector<Student*> sts = scope_students();
    const std::string exam = combo_key(exam_combo_);

    if (sts.empty()) {
        info_->setText(QStringLiteral("没有可排名的学生"));
        return;
    }
    if (exam.empty()) {
        info_->setText(QStringLiteral("还没有考试数据"));
        return;
    }

    RankManager ranker;
    const bool descend = order_combo_->currentData().toInt() == 1;
    const int mode = mode_combo_->currentData().toInt();

    std::vector<RankEntry> ranks;
    QString score_label;
    if (mode == 0) {
        ranks = ranker.rank_total(sts, exam, descend);
        score_label = QStringLiteral("总分");
    } else if (mode == 1) {
        ranks = ranker.rank_average(sts, exam, descend);
        score_label = QStringLiteral("平均分");
    } else {
        const std::string subject = combo_key(subject_combo_);
        if (subject.empty()) {
            info_->setText(QStringLiteral("该次考试没有科目"));
            return;
        }
        ranks = ranker.rank_subject(sts, exam, subject, descend);
        score_label = qs(subject);
    }

    table_->setHorizontalHeaderItem(3, new QTableWidgetItem(score_label));
    table_->setRowCount(static_cast<int>(ranks.size()));
    for (int i = 0; i < static_cast<int>(ranks.size()); ++i) {
        const RankEntry& r = ranks[static_cast<std::size_t>(i)];
        QString rank_text = QString::number(r.rank);
        if (r.tied) rank_text += QStringLiteral("*");
        set_cell(table_, i, 0, rank_text);
        set_cell(table_, i, 1, qs(r.stu->acc.id));
        set_cell(table_, i, 2, qs(r.stu->acc.name));
        set_cell(table_, i, 3, qfmt(r.score));
        if (highlight_ != nullptr && r.stu == highlight_) {
            for (int c = 0; c < 4; ++c) {
                if (QTableWidgetItem* item = table_->item(i, c))
                    item->setBackground(QColor(QStringLiteral("#fff3cd")));
            }
        }
    }

    info_->setText(QStringLiteral("【%1 · %2】共 %3 人，名次按 1,1,3 规则（* 表示与上一名并列）")
                       .arg(qs(exam), teacher_mode_ ? score_label : QStringLiteral("排名"),
                            QString::number(ranks.size())));
}

// ============================================================
//  修改密码
// ============================================================
ChangePasswordTab::ChangePasswordTab(GradeSystem& sys, Role role,
                                     const std::string& user_id, QWidget* parent)
    : RefreshableTab(parent), sys_(sys), role_(role), user_id_(user_id) {
    old_ = new QLineEdit(this);
    first_ = new QLineEdit(this);
    second_ = new QLineEdit(this);
    old_->setEchoMode(QLineEdit::Password);
    first_->setEchoMode(QLineEdit::Password);
    second_->setEchoMode(QLineEdit::Password);

    auto* form = new QFormLayout;
    form->addRow(QStringLiteral("原密码"), old_);
    form->addRow(QStringLiteral("新密码"), first_);
    form->addRow(QStringLiteral("确认新密码"), second_);

    message_ = new QLabel(this);
    auto* save = new QPushButton(QStringLiteral("修改密码"), this);

    connect(save, &QPushButton::clicked, this, [this] {
        if (first_->text() != second_->text()) {
            message_->setText(QStringLiteral("两次输入的新密码不一致，未修改。"));
            return;
        }
        const std::string policy = extra::PasswordPolicy::validate(ss(first_->text()));
        if (!policy.empty()) {
            message_->setText(QStringLiteral("新密码不符合要求：%1，未修改。").arg(qs(policy)));
            return;
        }
        if (sys_.modify_password(role_, user_id_, ss(old_->text()), ss(first_->text()))) {
            message_->setText(QStringLiteral("密码修改成功。"));
            old_->clear();
            first_->clear();
            second_->clear();
        } else {
            message_->setText(QStringLiteral("原密码不正确，修改失败。"));
        }
    });

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(message_);
    auto* buttons = new QHBoxLayout;
    buttons->addWidget(save);
    buttons->addStretch();
    layout->addLayout(buttons);
    layout->addStretch();
}
