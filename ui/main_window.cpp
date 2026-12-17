#include "main_window.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QTabWidget>
#include <QVBoxLayout>

#include "tabs.h"

MainWindow::MainWindow(GradeSystem& sys, User& user, QWidget* parent)
    : QDialog(parent), sys_(sys), user_(user) {
    setWindowTitle(QStringLiteral("学生成绩管理系统"));
    resize(1040, 680);

    auto* top = new QHBoxLayout;
    auto* title = new QLabel(QStringLiteral("当前用户：%1（%2）")
                                 .arg(qs(user_.acc.name), qs(user_.role_name())),
                             this);
    title->setStyleSheet(QStringLiteral("font-size: 15px; font-weight: bold;"));
    top->addWidget(title);
    top->addStretch();
    auto* logout = new QPushButton(QStringLiteral("退出登录"), this);
    top->addWidget(logout);
    connect(logout, &QPushButton::clicked, this, &QDialog::accept);

    auto* tabs = new QTabWidget(this);
    switch (user_.role()) {
        case Role::Student: {
            auto* stu = static_cast<Student*>(&user_);
            tabs->addTab(new StudentInfoTab(sys_, stu->acc.id), QStringLiteral("个人信息"));
            tabs->addTab(new StudentScoresTab(sys_, stu->acc.id), QStringLiteral("我的成绩"));
            tabs->addTab(new RankingTab(sys_, false, nullptr, stu), QStringLiteral("排名"));
            tabs->addTab(new StudentLoginTab(sys_, stu->acc.id), QStringLiteral("登录记录"));
            tabs->addTab(new StudentExportTab(sys_, stu->acc.id), QStringLiteral("导出报表"));
            tabs->addTab(new ChangePasswordTab(sys_, Role::Student, stu->acc.id),
                         QStringLiteral("修改密码"));
            break;
        }
        case Role::Teacher: {
            auto* tch = static_cast<Teacher*>(&user_);
            tabs->addTab(new TeacherClassesTab(sys_, tch->acc.id), QStringLiteral("我的班级与学生"));
            tabs->addTab(new TeacherSearchTab(sys_, tch->acc.id), QStringLiteral("检索/编辑学生"));
            tabs->addTab(new TeacherScoreTab(sys_, tch->acc.id), QStringLiteral("录入成绩"));
            tabs->addTab(new TeacherStatsTab(sys_, tch->acc.id), QStringLiteral("成绩统计"));
            tabs->addTab(new ScoreChartTab(sys_, tch->acc.id, false), QStringLiteral("成绩可视化"));
            tabs->addTab(new RankingTab(sys_, true, tch, nullptr), QStringLiteral("班级排名"));
            tabs->addTab(new TeacherExportTab(sys_, tch->acc.id), QStringLiteral("导出报表"));
            tabs->addTab(new ChangePasswordTab(sys_, Role::Teacher, tch->acc.id),
                         QStringLiteral("修改密码"));
            break;
        }
        case Role::Admin: {
            auto* adm = static_cast<Admin*>(&user_);
            tabs->addTab(new AdminAccountsTab(sys_, adm->acc.id), QStringLiteral("账号管理"));
            tabs->addTab(new AdminClassTab(sys_, adm->acc.id), QStringLiteral("班级管理"));
            tabs->addTab(new AdminSubjectTab(sys_, adm->acc.id), QStringLiteral("科目管理"));
            tabs->addTab(new AdminScoresTab(sys_, adm->acc.id), QStringLiteral("成绩管理"));
            tabs->addTab(new ScoreChartTab(sys_, "", true), QStringLiteral("成绩可视化"));
            tabs->addTab(new AdminLogTab(sys_, adm->acc.id), QStringLiteral("审计日志"));
            tabs->addTab(new AdminImportTab(sys_, adm->acc.id), QStringLiteral("导入导出"));
            tabs->addTab(new AdminBackupTab(sys_, adm->acc.id), QStringLiteral("备份恢复"));
            tabs->addTab(new ChangePasswordTab(sys_, Role::Admin, adm->acc.id),
                         QStringLiteral("修改密码"));
            break;
        }
    }

    connect(tabs, &QTabWidget::currentChanged, this, [tabs](int) {
        if (auto* tab = dynamic_cast<RefreshableTab*>(tabs->currentWidget()))
            tab->refresh();
    });

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(top);
    layout->addWidget(tabs, 1);
}
