# 学生成绩管理系统（C++ 课程实践）

基于控制台的学生成绩管理系统，支持学生、教师、超级管理员三类角色。
采用面向对象设计（User 继承体系），数据以 JSON 持久化，无需数据库。

---

## 一、项目状态

| 阶段 | 内容 | 状态 |
|---|---|---|
| Phase 1 | 核心骨架：数据模型 / User 体系 / JSON 持久化 / 登录 / 索引 | ✅ 完成 |
| Phase 2 | 学生端、教师端业务菜单（含排名 1,1,3、成绩统计） | ✅ 完成（PR #2 已合并） |
| Phase 3 | 管理员端菜单、TXT 导入导出、日志 / 备份恢复 | ✅ 完成（C 的扩展层已合并） |
| Phase 4 | 联调、测试、报告、答辩 | 🟡 进行中 |

当前可运行状态：编译通过，三类角色都能登录；学生端 / 教师端功能完整；
管理员登录后进入完整的管理员菜单（学生 / 教师 / 管理员账号、班级、科目、成绩、
导入导出、统计可视化、操作日志、备份恢复、账号安全）；数据层（CRUD、班级、科目、
批量导入、密码哈希、审计日志、写盘安全）已全部就绪。

- core 接口已冻结（只加不改），新增接口都会同步写到本文件 §五。
- 回归测试：C 的 `tests/extra_selftest.cpp`（101 项，单独编译，见 §二）；
  A 的 220+ 项断言测试目前在开发机临时目录跑。
- Qt 界面版已在 `ui/`（登录 + 学生 / 教师 / 管理员三端页面，默认 `S3_BUILD_UI=OFF` 不参与构建），见 §二。
- C 的扩展层交付说明和给 A 的接口清单在 `docs/C-交付说明.md`、`docs/C-对A的接口清单.md`，接口已全部补齐，见 §十一。

---

## 二、构建与运行

环境要求：CMake ≥ 3.16、支持 C++17 的编译器（实测 MinGW-w64 g++ 15.2；
MSVC 2019+ 也可）。无需联网，JSON 库已在 `third_party/` 里。

```bash
# 1. 配置（生成器可换成 Ninja / "Visual Studio 17 2022"）
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Debug

# 2. 编译
cmake --build build -j 8

# 3. 运行（在项目根目录运行，data/ 会建在当前目录）
./build/spring3.exe
```

- 启动后按提示输入 `a`（学生）/ `b`（教师）/ `c`（管理员）选择角色，`q` 退出。
- 数据目录默认为**当前工作目录**下的 `data/`；删掉它等于重置系统。
  控制台版和 Qt 界面版都支持把**第一个命令行参数**作为数据目录
  （`spring3.exe 路径\data` / `spring3_ui.exe 路径\data`），
  想让两个程序同时跑又互不影响，就给它们各传一个不同的目录。
- 首次运行自动创建管理员 `admin / admin123`，登录后请尽快改密码。
- `data/` 里的 JSON 若损坏，程序会直接中止并把它备份成 `*.bak`，
  不会覆盖原始数据（详见 §六）。

### 构建 Qt 界面版（可选，默认不编）

`S3_BUILD_UI=ON` 会额外生成 `spring3_ui.exe`（登录窗口 + 三端完整页面），
控制台版 `spring3.exe` 照常编。**必须用 Qt 自带的 MinGW 13.1.0 编译，
不能和 `E:\mingw64` 的 g++ 15.2 混用**：Qt 官方 MinGW 包是 MSVCRT 构建，
而 `E:\mingw64` 那套是 UCRT，运行时跨 CRT 释放内存会随机崩（已实测）。

```bash
cmake -S . -B build-ui -G "MinGW Makefiles" -DS3_BUILD_UI=ON ^
  -DCMAKE_PREFIX_PATH=E:/1/Qt/6.8.3/mingw_64 ^
  -DCMAKE_CXX_COMPILER=E:/1/Qt/Tools/mingw1310_64/bin/g++.exe ^
  -DCMAKE_MAKE_PROGRAM=E:/1/Qt/Tools/mingw1310_64/bin/mingw32-make.exe

cmake --build build-ui -j 8

# 运行：把 Qt 的 bin 加进 PATH（或发布时用 windeployqt 拷 DLL）
set PATH=E:\1\Qt\6.8.3\mingw_64\bin;%PATH%
build-ui\ui\spring3_ui.exe            # 数据目录默认 ./data，也可传参：spring3_ui.exe 路径\data
```

当前界面结构：`ui/main.cpp`（入口）、`ui/login_dialog.*`（登录）、
`ui/main_window.*`（按角色挂标签页）、`ui/tabs.h` + 各 `*_tabs.cpp`（三端页面）、
`ui/ranking_tab.cpp`（排名页 + 修改密码页）。全部走 `GradeSystem` 公有接口，
不复用 `src/business/` 里的终端菜单（排名 / 统计 / 报表导出直接调 B 的纯函数）。

| 角色 | 页面（标签页） |
|---|---|
| 学生 | 个人信息、我的成绩（含平均分/绩点）、排名（总分/平均分/单科，升降序；**只显示名次，不显示其他同学的成绩**）、登录记录、导出报表、修改密码 |
| 教师 | 我的班级与学生、检索/编辑学生、录入成绩、成绩统计（含不及格）、**成绩可视化（各科平均分柱状图 / 及格率饼图 / 成绩分布直方图，仅限自己的班级）**、班级排名、导出（综合报表 + 学生名单 / 成绩单 / 排名表 / 统计报表四类独立文件）、修改密码 |
| 管理员 | 账号管理（学生/教师/管理员：新建、编辑、分班、禁用、解锁、重置密码、删除、任教科目/班级；**批量新建教师、批量禁用/启用/删除/重置密码、按范围批量重置全部用户密码**）、班级管理（新建/编辑/删除）、科目管理（新增/改名/强删）、**成绩管理（按学生查询/录入/修改成绩 + 班级成绩单）**、**成绩可视化（可选全校或任意班级）**、审计日志（含清空）、导入导出（学生 / 教师 / 成绩导入 + 模板；接入 C 的 DataImporter / DataExporter）、**备份恢复**、修改本人密码 |

### 模块自测（C 的扩展层）

`tests/extra_selftest.cpp` 不加入 `t` 库，单独编译并链接 `build/libt.a`：

```powershell
g++ -std=c++17 -Iinclude -Isrc/business -Ithird_party tests/extra_selftest.cpp build/libt.a -o build/extra_selftest.exe
.\build\extra_selftest.exe      # 预期 PASS=101 FAIL=0
```

（MSVC 版命令见 `docs/C-交付说明.md`。）

## 三、默认账号

首次运行若无管理员账号，程序自动创建：

| 角色 | 账号 | 密码 |
|---|---|---|
| 超级管理员 | `admin` | `admin123` |

- 学生 / 教师账号由管理员创建（Phase 3）。
- 删除 `data/` 目录即可重置系统。

登录流程：启动后输入 `a`（学生）/ `b`（教师）/ `c`（管理员），再输入账号密码。

---

## 四、目录结构与分工

```
project/
├── CMakeLists.txt
├── third_party/json.hpp    # 第三方 JSON 库（无需联网）
├── include/
│   ├── model.h              # [A] 数据模型 + User 继承体系
│   ├── GradeSystem.h        # [A] 核心类接口（冻结，只加不改）
│   ├── menu.h               # [B] Menu 抽象基类（多态考点）
│   ├── menus.h              # 三人约定：三个菜单入口签名
│   └── utils.h              # [A] 时间工具
├── src/
│   ├── GradeSystem.cpp      # [A] 登录 / 索引 / CRUD / 班级科目 / 批量导入
│   ├── persistence.cpp      # [A] JSON load / save（原子写 + 坏文件保护）
│   ├── user.cpp             # [A] 密码哈希与账号
│   ├── utils.cpp            # [A] 时间格式化
│   ├── main.cpp             # [A] 登录循环 + 角色分发
│   ├── business/            # [B] 学生端 / 教师端菜单、排名、统计、控制台工具
│   ├── extra/               # [C] 管理员菜单、导入导出、可视化、备份、日志、安全策略
│   └── (无菜单占位文件：menus_stub.cpp 已随 C 的菜单删除)
├── tests/extra_selftest.cpp # [C] 模块自测（不加入 t 库，单独编译）
├── demo-data/               # 演示数据 CSV（90 学生 + 720 条成绩）与账号说明
├── docs/                    # 报告写作参考资料 / C 交付说明 / 给 A 的接口清单
├── ui/                      # Qt 界面版（默认不编，-DS3_BUILD_UI=ON 才参与）
│   ├── CMakeLists.txt       # spring3_ui target，链接 t + Qt6::Widgets
│   ├── main.cpp             # 界面入口（加载数据、循环登录）
│   ├── login_dialog.*       # 登录窗口
│   ├── main_window.*        # 按角色挂标签页的主窗口
│   ├── ui_common.h          # 表格/下拉框/班级列表等界面小工具
│   ├── tabs.h               # 各标签页类声明
│   ├── ranking_tab.cpp      # 排名页 + 修改密码页
│   ├── chart_widgets.*      # QPainter 自绘柱状图 / 饼图 / 直方图（不依赖 QtCharts）
│   ├── chart_tab.cpp        # 成绩可视化页（教师仅本班 / 管理员可选全校或任意班级；学生端不挂载）
│   ├── student_tabs.cpp     # 学生端页面
│   ├── teacher_tabs.cpp     # 教师端页面
│   └── admin_tabs.cpp       # 管理员端页面
└── data/                    # 运行时自动生成（JSON，已在 .gitignore）
```

| 成员 | 负责模块 | 文件边界 |
|---|---|---|
| A（本人） | core：模型 / 持久化 / 账号 / 索引 / 校验 / 班级科目 / 导入 / 审计日志 | `include/model.h` `GradeSystem.h` `src/GradeSystem.cpp` `persistence.cpp` `user.cpp` `utils.cpp` `main.cpp` |
| B | 学生端、教师端菜单；排名与统计算法 | `src/business/*` `include/menu.h` |
| C | 管理员端菜单；TXT/CSV 导入导出；可视化 / 日志 / 备份恢复 / 账号安全 | `include/extra/*` `src/extra/*` `tests/extra_selftest.cpp` `docs/*`、`CMakeLists.txt` 的源文件列表 |

---

## 五、接口契约（改动需全组通知）

`GradeSystem.h` 冻结后：**只加方法，不改已有签名**。

### 登录 / 账号

```cpp
User* login(Role r, const std::string& id, const std::string& pwd); // 失败返回 nullptr
bool  modify_password(Role r, const std::string& id,
                      const std::string& oldpwd, const std::string& newpwd);
bool  reset_password(Role r, const std::string& id, const std::string& newpwd); // 管理员
bool  set_disabled(Role r, const std::string& id, bool disabled);               // 管理员

// 登录失败锁定（仅学生账号）：学生账号密码连续错 3 次锁定；
// 锁定期内密码正确也不放行，需管理员 unlock_account / reset_password 解锁；
// 教师 / 管理员账号永不锁定（is_locked 恒 false、failed_login_attempts 恒 0）
static constexpr int max_login_attempts();                 // 3
bool  is_locked(Role r, const std::string& id) const;
int   failed_login_attempts(Role r, const std::string& id) const;
bool  unlock_account(Role r, const std::string& id);
// 密码强度（复用 C 的 extra::PasswordPolicy，见 include/extra/security.h）：
//   至少 8 位、同时含字母和数字、不能有空白字符
//   modify_password / reset_password 新密码不合格直接返回 false；
//   add_student / add_teacher / add_admin / import_students_batch / import_teachers_batch 同样校验初始密码
//   reset_password 成功后会顺手清零失败次数并解锁
```

### 查询（B / C 只用这些，不碰私有成员）

```cpp
Student* find_student(const std::string& id);
Teacher* find_teacher(const std::string& id);
std::vector<Student*> students_of_class(const std::string& class_id) const;
const std::vector<std::unique_ptr<Student>>& all_students() const;
const std::vector<std::unique_ptr<Teacher>>& all_teachers() const;
const std::vector<std::unique_ptr<Admin>>& all_admins() const;
const std::vector<std::string>& subjects() const;
const std::vector<class_info>& classes() const;

// 审计日志（只读，管理员端展示用）
const std::vector<log_entry>& logs() const;
std::vector<log_entry> recent_logs(std::size_t n = 0) const;   // 最新在前，0 = 全部
bool clear_logs();   // 清空全部日志并立即 save()；不自动追加日志（调用方自己补审计记录）
```

### 写入（内部自动 `save()`，含 0~100 校验）

```cpp
bool set_score(stu_id, exam_name, subject, score);
bool add_student(std::unique_ptr<Student> s);
bool add_teacher(std::unique_ptr<Teacher> t);
bool add_admin(std::unique_ptr<Admin> a);
bool remove_student(const std::string& id);

// 账号资料维护（管理员端）
bool remove_teacher(const std::string& id);        // 级联清掉班主任引用
bool remove_admin(const std::string& id);          // 至少要保留一个管理员
bool update_student_profile(id, name, gender, grade, phone);   // 整表覆盖，空串=清空
bool update_teacher_profile(const std::string& id, const std::string& name);
bool set_teacher_subjects(const std::string& id,
                          const std::vector<std::string>& subjects);  // 去空白/去重/丢空项
```

审计日志的落盘时机：`append_log()` 只改内存。管理员端想留痕，**先 `append_log(...)`
再调用写方法**，日志会随那次写操作内部的 `save()` 一起落盘。

### 批量导入（A 提供，C 的导入导出直接用）

```cpp
struct score_row {                 // 外部 CSV/TXT 由业务层解析成这些行
    std::string stu_id, exam_name, exam_date, subject;   // exam_date 空 = 当天
    double score = 0.0;
};

struct ImportResult {
    std::size_t total = 0, imported = 0, skipped = 0;
    std::vector<import_error> errors;   // {index, key, reason}
    bool ok() const;                    // errors 为空且 imported == total
};

bool import_students_batch(const std::vector<Student>& batch,
                           ImportResult& result, bool skip_bad = false);
bool import_teachers_batch(const std::vector<Teacher>& batch,
                           ImportResult& result, bool skip_bad = false);
bool import_scores_batch(const std::vector<score_row>& batch,
                         ImportResult& result, bool skip_bad = false);
```

导入语义：

1. **整批只落盘一次**：N 条记录一共一次 `save()`，不要循环调 `add_student / set_score`。
2. `skip_bad = false`（默认）**全或无**：任何一条不合格，一条都不写，`result.errors` 列出所有坏行（下标 + 定位 + 原因）。
3. `skip_bad = true`：跳过坏行写入好行，`result.skipped` 计数，返回 `true` 表示至少写入一条。
4. 学生导入会校验：学号非空 / 不重复（含批次内）/ 班级必须已存在 / 成绩 0~100。
   所以 **先导班级，再导学生**；班级不存在时该行失败（`skip_bad` 可跳过）。
5. 成绩导入会校验：学号必须存在 / 考试名与科目非空 / 分数 0~100 / 批次内同 (学号,考试,科目) 不重复。
6. 落盘失败（磁盘满、目录不可写）会把内存改动**回滚**并返回 `false`，不会出现"界面显示成功、文件里没有"。

### 班级 / 科目（A 新增，C 的管理员端直接用）

```cpp
// 班级
const class_info* find_class(const std::string& class_id) const;
bool add_class(const class_info& c);
bool update_class(const class_info& c);
bool remove_class(const std::string& class_id);
bool assign_head_teacher(const std::string& class_id, const std::string& teacher_id);
bool set_student_class(const std::string& stu_id, const std::string& class_id);
bool add_teacher_class(const std::string& teacher_id, const std::string& class_id);
bool remove_teacher_class(const std::string& teacher_id, const std::string& class_id);

// 科目
bool has_subject(const std::string& subject) const;
bool add_subject(const std::string& subject);
bool remove_subject(const std::string& subject, bool force = false);
bool rename_subject(const std::string& from, const std::string& to);
std::size_t count_scores_of_subject(const std::string& subject) const;
```

语义约定：

1. 字符串参数一律先去掉首尾空白；`class_id` 按去空白后的值存储。
2. 返回 `false` = 校验没过，**且一处数据都没改**（不会出现改了一半又被 `save()` 落盘）。
3. 空串有语义：`set_student_class(id, "")` 取消分班，`assign_head_teacher(cid, "")` 取消班主任。
4. 删除有引用的数据默认拒绝：删班前先看 `students_of_class(cid).size()`，删科目前先看
   `count_scores_of_subject()`；确认后才用 `remove_subject(..., true)` 强删（历史成绩保留原科目名）。
5. **班主任 ≠ 任教班级**：`assign_head_teacher` 只写 `class_info.head_teacher_id`；
   教师端能看到哪些班由 `teacher.teach_class_ids` 决定，用
   `add_teacher_class / remove_teacher_class` 维护。`classes_for_teacher()` 现在**严格只认
   `teach_class_ids`**：为空时教师看不到任何班级（菜单提示联系管理员），不再回退到全部班级，
   避免越权；管理员可用控制台菜单或 Qt 账号管理里的【任教班级】给教师分配。
6. 科目改名会连所有学生历史成绩里的科目名一起改，避免排名 / 统计里出现"新旧两个科目"。
7. 班级 / 科目仍存 `classes.json` / `subjects.json`，写操作内部已 `save()`，不新增索引。

### 规则

1. **不得直接访问 `GradeSystem` 私有成员**，一律走公有方法。
2. 菜单函数签名固定为 `(GradeSystem&, User&)`，内部 `dynamic_cast<Student*>` 取业务数据。
3. 改密码统一调 `modify_password`，不要自行拼 hash。
4. 批量操作调 `import_*_batch`，**不要循环调 `add_student`**（避免 N 次落盘）。
5. 修改 `GradeSystem.h` 公共接口须在群里通知，改完全组拉最新。
6. 建班 / 分班 / 建科目一律走上面那组方法，**不要自己去改 `classes()` 返回的 vector**
   （那是 `const` 引用，改不进去；要改只能走方法，否则不会落盘）。

---

## 六、数据存储

- 主存储：`data/` 下 JSON，程序启动 `load()` 读入，写操作后立即 `save()`。
- 文件：`students.json` `teachers.json` `admins.json` `classes.json` `subjects.json` `logs.json`。
- 索引：`unordered_map<string, size_t>`，**内存派生数据，不落盘**，启动时 `rebuild_index()`。
- 日志：`logs.json` 由 `append_log()` 追加，**只保留最近 2000 条**（`log_limit()`），
  防止文件无限增长；管理员端用 `logs()` / `recent_logs(n)` 只读展示，别自己写 `logs.json`。
- 密码：**加盐 + 迭代 FNV-1a**，不存明文。存储格式
  `fnv1a$<迭代次数>$<salt:16 位十六进制>$<digest:16 位十六进制>`，
  迭代 10000 次，比对用常量时间。迭代次数随密文存，方便以后调高不破坏旧数据。
  - 旧数据里的明文密码**在下次登录成功时自动升级**成哈希并落盘，无需手动迁移。
  - `add_*` / 批量导入进来的明文密码会在入库时自动转成哈希。
  - 课程级实现：FNV-1a 不是密码学安全的 KDF，生产应换 bcrypt / scrypt / argon2。
- 密码强度：统一走 `extra::PasswordPolicy`（`include/extra/security.h`）：
  至少 8 位、同时含字母和数字、不能有空白字符；不满足时写操作返回 `false` 且不改数据。
- 账号安全字段：`account_info` 里的 `failed_login_attempts` / `locked` 由登录逻辑维护：
  **仅学生账号**密码连续错 3 次会置为锁定并落盘（记录 `login_failed` 日志），锁定期内密码正确也不放行；
  **教师 / 管理员账号永不锁定**（密码错误不计数，旧数据里的锁定标记在登录时被清掉）。
  这两个字段在登录成功或 `unlock_account` / `reset_password` 时清零；管理员端可解锁学生账号。
- 备份：直接复制 `data/` 目录即可；恢复同理。

### 写盘安全（A 已实现）

1. **原子写**：每个文件先写 `<name>.json.tmp`，成功后再整体替换正式文件。
   写到一半崩溃只会留下 `.tmp`，正式文件保持上一次的完整内容，**不会被截断成半截 JSON**。
2. **写失败会返回 `false`**：`save()` 现在检查流状态与 `rename` 结果，磁盘满 / 目录不可写都能发现；
   批量导入据此回滚内存改动。
3. **坏文件保护**：`load()` 发现任何 JSON 解析失败时，
   - 把该文件备份成 `<文件>.bak`（不再覆盖原件），
   - 置内部标记，**本次启动所有 `save()` 一律拒绝**，
   - `main()` 直接中止并提示，而不是"用空数据集继续"。
     这一条修掉了旧版的真实数据丢失隐患：以前坏一个字符，下次任意写操作就会把整份数据写成 `[]`。

---

## 七、关键设计说明

1. **User 继承体系**：抽象基类 `User`（虚析构 + 纯虚 `role()`），业务数据在派生类
   `Student / Teacher / Admin`；账号字段集中到 `account_info`，便于序列化。
2. **存储扁平化**：学生通过 `class_id` 关联班级，不做嵌套；`vector<unique_ptr<T>>`
   保证扩容后对象地址稳定，登录返回的裸指针不会悬空。
3. **索引存下标不存指针**：`unordered_map<string, size_t>`；删除采用末尾交换法，O(1)。
4. **持久化分离**：JSON 主存储、按类型分文件；`to_json / from_json` 与类型同处
   `namespace sms`，由 ADL 被 nlohmann/json 自动发现。
5. **多态与内存**：`unique_ptr<User>` 支撑三张用户表；菜单层通过 `role()` 分发，
   不把菜单放进 User，保持 core 不依赖业务层。

---

## 八、第三方库
用于持久化

## 九、给 B / C 的交接说明

- 菜单函数声明见 `include/menus.h`；三个入口的实现已分别落在
  `src/business/student_menu.cpp`、`src/business/teacher_menu.cpp`、`src/extra/admin_menu.cpp`
  （`src/menus_stub.cpp` 已删除）。
- 登录后获得 `User&`；学生用 `dynamic_cast<Student&>(u)`，教师用 `Teacher&`。
- 数据访问只走 `GradeSystem` 公有方法；写操作内部已 `save()`，业务层不必手动落盘。
- 批量导入请调用 `import_students_batch / import_teachers_batch / import_scores_batch`，
  解析外部 CSV/TXT 的职责在业务层（C 的 `import_export.cpp`），
  **JSON 库只负责解析后的落盘与回滚，不是外部文件解析器**。
- 若序列化函数需要跨文件复用，请将其移到 `include/serialization.h` 并加 `inline`，
  且保持定义在 `namespace sms` 中（否则 ADL 找不到）。

---

## 十、剩余任务与分工

> 现状：core（A）功能已清零并补齐 C 需要的接口；学生端 / 教师端（B）已完成并合并；
> C 的管理员端 + 导入导出 + 可视化 / 日志 / 备份 / 账号安全已合并到 main。
> 剩下的主要是全组的报告 / 演示物。

### 总览

| 任务 | 负责人 | 状态 |
|---|---|---|
| 管理员端菜单 / 导入导出 / 可视化 / 日志 / 备份 / 账号安全 | C | ✅ 已交付并合并（见 §十一） |
| 解锁接口、清空日志、管理员列表、密码策略接入（学生账号 3 次失败锁定；教师/管理员不锁定） | A | ✅ 已补齐 |
| Qt 界面（`ui/`，默认不编） | A | ✅ 登录 + 三端页面（学生 6 / 教师 8 / 管理员 9 页，含可视化、成绩管理、导入导出、备份恢复、批量账号操作） |
| 清理 `business/biz_common.h` 过时注释 | B | ✅ 已做（PR #3） |
| 演示种子数据（3 班 × 30 人 + 两次考试） | A/B | ✅ 已重置为演示起点：`demo-data/` 提供新的教师/学生/成绩 CSV；本地 `data/` 仅 admin + C1/C2/C3 + 4 科目，按 `demo-data/README.md` 依次导入即可 |
| 课程设计报告 | 全员分摊 | 待做（1~2 天） |
| 答辩 PPT | 任一人 | 待做（0.5~1 天） |
| 联调支持 / 架构章节 | A | 随时 |

### 全员

- **课程设计报告**：A 写架构 / 类图 / 接口契约 / 持久化与安全；B 写排名与统计算法；
  C 写管理员端与导入导出；最后统一核对截图与数据。
- **演示种子数据**：3 个班各 30 人、两次考试、几组同分（演示 1,1,3 并列规则）。
- **答辩 PPT**：演示动线 + 架构图 + 亮点（写盘安全、密码哈希、批量导入回滚、学生只看名次的隐私控制）。

---

## 十一、C 扩展层交付（已合并）

C 的扩展层（管理员端菜单、TXT/CSV 导入导出、统计可视化、操作日志检索、
数据备份恢复、账号安全）已合并进 `main`，交付说明见 `docs/C-交付说明.md`。
C 需要的接口（`docs/C-对A的接口清单.md`）已全部由 A 补齐：

| C 的接口需求 | A 的落实 |
|---|---|
| `all_admins()` | ✅ `GradeSystem.h` 已有（与 `all_students()` 同风格） |
| 登录失败锁定：`is_locked` / `failed_login_attempts` / `unlock_account` + `account_info` 字段 | ✅ 接口与字段均保留；**仅学生账号**密码连续错 3 次锁定（记录 `login_failed`），锁定期内不放行；**教师/管理员永不锁定**，旧数据残留标记在登录时清除 |
| `clear_logs()` | ✅ 清空并 `save()`，失败回滚；不自动追加日志 |
| 密码强度 `extra::PasswordPolicy` | ✅ `modify_password` / `reset_password` / `add_*` / `import_students_batch` 统一校验；B 的菜单和 Qt 界面的提示同步成同一规则 |
| （可选）`reset_password` 解除锁定 | ✅ 仍会清零旧数据里的锁定标记 |
| （可选）删科目 / 改科目名同步 `Teacher::subjects` | ✅ `remove_subject` / `rename_subject` 同步 |

C 的 `include/extra/core_compat.h` 是编译期探测（有接口就调用、没有就提示），
接口补上后 C 的菜单自动生效，C 的业务代码不需要改。



