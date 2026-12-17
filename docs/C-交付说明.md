# C 扩展层交付说明

- 仓库：<https://github.com/szh20070223/SGM>，基线 `main` = `209f1bf`
- 本地分支：`c/extra`
- 约束：没有改动 A 的 `include/model.h`、`GradeSystem.h`、`GradeSystem.cpp`、
  `persistence.cpp`、`user.cpp`、`utils.cpp`、`main.cpp`，也没有改 B 的 `src/business/*`。
- 唯一改动的共享文件是 `CMakeLists.txt`（源文件列表、include 路径、MSVC 的 `/utf-8`）、
  `.gitignore`（增加 `backups/`）和 `README.md` 的 C 状态说明。

## 一、交付文件

```
include/extra/
├── import_export.h      导入 / 导出 / 报表文本（C）
├── visualize.h          ASCII 柱状图 / 饼图 / 直方图（C）
├── backup.h             备份与恢复（C）
├── security.h           密码强度策略（C，供 A 衔接）
├── log_center.h         操作日志内存检索（C）
└── core_compat.h        对 A 待补接口的编译期探测（C）

src/extra/
├── admin_menu.h         内部 AdminMenu 类声明
├── admin_menu.cpp       入口、一级菜单、账号/管理员管理、账号安全
├── admin_data_menu.cpp  班级、科目、成绩查询与录入
├── admin_io_menu.cpp    导入导出、统计可视化、日志、备份恢复
├── import_export.cpp
├── visualize.cpp
├── backup.cpp
├── security.cpp
└── log_center.cpp

tests/extra_selftest.cpp  C 层模块自测（不加入 t 库，不影响主构建）
docs/C-对A的接口清单.md   A 需要补的最小接口说明
```

另外：

- 删除 `src/menus_stub.cpp`，从 `CMakeLists.txt` 的 `t` 库源列表移除，管理员登录后不再
  是占位。
- `CMakeLists.txt` 增加 C 的 8 个源文件以及 `${PROJECT_SOURCE_DIR}/src/business` 的
  include 路径；另外补了 MSVC 的 `/utf-8`（基线原来没写，MSVC 19.44 编译中文源码会报
  C2001，实际验证是基线自身的问题，与 C 的代码无关）。
- `.gitignore` 增加 `backups/`。

## 二、菜单功能对照

登录管理员（默认 `admin / admin123`）后进入「管理员菜单」：

1. **学生账号管理**：列表、新建、批量新建（交互录入，一次落盘）、删除（可多个）、
   禁用/启用（可多个）、重置密码、分班（可多个学号）、修改资料（可清空性别/年级/电话）。
2. **教师账号管理**：列表、新建、批量新建、删除（可多个，班主任引用由 core 自动清）、
   禁用/启用、修改资料、任教科目、添加/移除任教班级、重置密码。
3. **管理员账号管理**：列表（依赖 A 的 `all_admins()`，当前先提示并显示当前登录者）、
   新建、删除（禁止删自己，至少保留一个管理员）。
4. **班级管理**：列表、新建、修改名称/年级、删除（有学生时自动拒绝）、
   指定/取消班主任。
5. **科目管理**：列表（显示成绩引用数）、新建、删除（有引用时确认后强制删除）、改名。
6. **成绩管理**：按学生查询、按班级查询成绩单、录入/修正成绩（可新建考试，复用 B 的
   排名/统计函数和格式）。
7. **批量导入 / 导出**：
   - 导入学生（TXT/CSV，3/6/7 列，逐行报行号+原因，支持跳过坏行）；
   - 导入成绩（5/4 列，逐行校验，支持跳过坏行）；
   - 导出学生信息、成绩单、排名表、统计报表、操作日志（TXT，UTF-8 BOM，带时间戳，
     分类放在 `exports/{students,scores,rankings,stats,logs}/`）；
   - 生成导入模板（CSV，`exports/templates/`）。
8. **统计与可视化**：统计表（各科平均/最高/最低/及格率/不及格人数，含总分）+
   各科平均分柱状图 + 等级分布饼图 + 成绩分布直方图；也可直接导出统计报表。
9. **操作日志**：最近 N 条、按关键字/账号/时间检索、导出全部或筛选结果、清空
   （清空需要 A 的 `clear_logs()`）。所有修改操作先 `append_log` 再调用写接口。
10. **数据备份与恢复**：创建 `backups/<YYYYMMDD_HHMMSS>/`（含 data/ 下全部 JSON 和
    说明文件）、查看列表、恢复（先确认；自动做 pre_restore 安全备份；校验备份 JSON；
    覆盖 data/ 中 JSON 后 `sys.load()`；恢复后写审计日志）。
11. **账号安全**：解锁（需要 `unlock_account()`）、重置指定账号密码、按角色批量重置
    密码（“全部管理员/所有用户”需要 `all_admins()`）。密码强度统一走
    `PasswordPolicy`（至少 8 位、字母+数字、不含空白）。

危险操作（删除账号/班级/科目、清空日志、恢复备份）都有确认；日志使用 core 的
`logs.json`，没有另建 `app.log`。

## 三、导入格式与导出目录

学生导入（UTF-8；表头可省略；`#` 开头为注释；逗号或制表符分隔）：

- 3 列：`学号,姓名,班级`
- 6 列：`学号,姓名,性别,年级,班级,电话`
- 7 列：`学号,姓名,性别,年级,班级,电话,初始密码`
- 初始密码留空时使用 `Student123`；班级必须已存在；同一文件内学号不能重复。
- 学号允许 1~32 位 ASCII 字母/数字/`_`/`-`；支持带引号、含逗号的字段（例如姓名）。

成绩导入：

- 5 列：`学号,考试名称,考试日期,科目,成绩`
- 4 列：`学号,考试名称,科目,成绩`（日期留空 = 当天）

导出目录：

```
exports/
├── students/students_<时间戳>.txt
├── scores/scores_<时间戳>.txt
├── rankings/ranking_{total|average|subject}_{desc|asc}_<时间戳>.txt
├── stats/statistics_<时间戳>.txt
├── logs/logs_<时间戳>.txt
└── templates/students_template_<时间戳>.csv
    templates/scores_template_<时间戳>.csv
```

所有报表文本都来自 `DataExporter` 的同一组静态渲染函数，屏幕显示和文件内容一致；
排名使用 B 的 `RankManager` / `print_rank_table`，统计使用 B 的 `StatsManager`，
班级/学生显示使用 B 的 `class_label` / `students_in_class` / `subjects_in_exam`。

## 四、构建与自测

### 构建（本机使用 VS 2022 的 MSVC 19.44 验证）

在“Developer Command Prompt / x64 Native Tools”里：

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
build\spring3.exe
```

本机 CMake 3.31.6 + Ninja 1.12.1 + MSVC 19.44：配置和编译通过，生成
`build\spring3.exe`。用 `c → admin → admin123` 登录后管理员菜单正常出现，不再有占位提示。

### 模块自测

`tests/extra_selftest.cpp` 不在 `t` 库源列表中，需要单独编译。它链接已经构建好的
`build\t.lib`，创建临时目录后自动清理：

```bat
cl /nologo /std:c++17 /utf-8 /EHsc /MDd ^
   /Iinclude /Isrc\business ^
   tests\extra_selftest.cpp build\t.lib ^
   /Fe:build\extra_selftest.exe
build\extra_selftest.exe
```

本机结果：`PASS=101 FAIL=0`（C 原交付时为 83 项；A 合并后补了教师导入 7 项、仅学生登录锁定 11 项测试）。覆盖：

- 密码策略（合格/不合格/强度标签）；
- ASCII 柱状图 / 饼图 / 直方图；
- 日志按关键字、账号、日期检索及时间边界校验；
- A 的可选接口探测（`all_admins` / `unlock_account` / `is_locked` /
  `failed_login_attempts` / `clear_logs` 的编译期分支）；
- 学生导入（BOM、表头、注释、3/6/7 列、默认密码、引号字段、班级不存在、重复学号、
  弱密码、`skip_bad` 与非 `skip_bad`、行号报告）；
- 教师导入（A 补测：3/4/5 列、默认密码 Teacher123、任教科目/班级按 `/` 分隔、
  弱密码/班级不存在/重复工号、`skip_bad` 与非 `skip_bad`、行号报告）；
- 成绩导入（4/5 列、重复键、越界分数、学号不存在、覆盖已有成绩）；
- 学生信息 / 成绩单 / 排名 / 统计 / 日志报表；
- 导出文件（BOM、分类目录）和模板；
- 备份创建、列表、恢复、损坏备份拒绝、恢复失败不破坏当前数据。

另外做了管理员菜单的脚本化端到端验证（临时脚本，不放进仓库）：覆盖管理员登录、
建班/科目/学生/教师、分配班主任与任教班级、录入 6 条成绩、查询、三图统计、日志检索
与导出、创建备份与界面恢复、管理员新建/删除/自删保护、解锁定/清空日志的缺失提示、
单个与批量重置密码、禁用/启用、导入学生与成绩、五种报表导出和模板生成；操作后核对
JSON 数据与审计动作，主要路径均通过。

## 五、依赖 A 的待办（已写入接口清单）

目前尚未生效的 C 菜单项：

1. 管理员账号“列表”的完整枚举，以及“批量重置所有用户/全部管理员密码”；
2. 账号安全里的“解锁账号”（以及登录失败 3 次锁定的实际生效）；
3. 日志管理里的“清空日志”。

原因都在 `docs/C-对A的接口清单.md`。其中第 1 项（`all_admins()`）是任务提示的接口清单
里没有列出、但需求实际需要的接口；C 无法在“不修改 A 文件、不读私有成员”的约束下绕过，
需要 A 补上。补上后 C 的菜单会自动使用，不需要再改 C 的代码。

## 六、本地 Git 状态

本地已在基线提交上创建分支 `c/extra`，C 的改动放在该分支的提交里（尚未 push，因为
当前环境没有 GitHub 推送凭据）。把这份仓库交给组里后，在 `c/extra` 上正常
`git push -u origin c/extra` 并开 PR 即可。
