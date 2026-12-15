// Qt 界面版入口（与 src/main.cpp 控制台版互不影响）
#include <QApplication>
#include <QMessageBox>

#include <memory>
#include <string>

#include "GradeSystem.h"
#include "login_dialog.h"
#include "main_window.h"

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("学生成绩管理系统"));

    // 数据目录：默认当前目录下的 data/，也可用第一个命令行参数指定
    const QString data_dir =
        (argc > 1) ? QString::fromLocal8Bit(argv[1]) : QStringLiteral("data");

    GradeSystem sys;
    if (!sys.load(data_dir.toStdString())) {
        QMessageBox::critical(
            nullptr, QStringLiteral("数据加载失败"),
            QStringLiteral("数据文件损坏或无法读取：\n%1\n\n"
                           "为避免覆盖原始数据，程序已中止。\n"
                           "损坏文件已备份为 *.bak，修复后重新运行。")
                .arg(data_dir));
        return 1;
    }

    // 与控制台版一致：首次运行自动创建默认管理员
    if (sys.find_admin("admin") == nullptr) {
        auto admin = std::make_unique<Admin>();
        admin->acc.id = "admin";
        admin->acc.name = "超级管理员";
        admin->set_password("admin123");
        sys.add_admin(std::move(admin));
    }

    for (;;) {
        LoginDialog login(sys);
        if (login.exec() != QDialog::Accepted || login.user() == nullptr) break;

        MainWindow main_window(sys, *login.user());
        main_window.exec();
    }
    return 0;
}
