# C 需要 A 补的最小接口清单

> 基线：`main` = `209f1bf`（2026-12-14）。
> C 的代码没有修改 A 的任何文件。下面这些接口当前不存在，C 已经用
> `include/extra/core_compat.h` 的 C++17 编译期探测做了“有就调用、没有就提示”。
> A 按下列签名补上后，C 的菜单自动生效，不需要再改 C 的业务代码。
> 若签名不一致，C 会继续显示“当前 core 还没有……接口，本项暂不可用”。
> 这些改动都是纯新增，不改变现有方法的签名。

## 1. 管理员列表 `all_admins()`（必须）

```cpp
// GradeSystem.h 公有区，与 all_students() / all_teachers() 保持同样风格
const std::vector<std::unique_ptr<Admin>>& all_admins() const { return admins_; }
```

**为什么需要**：任务要求“管理员账号：列表 / 新建 / 删除”，也要求“批量重置所有用户密码”。
`find_admin(id)` 只能按已知账号查，无法枚举全部管理员；而 C 不允许直接读私有成员或绕过
`GradeSystem` 去读 `admins.json`。任务提示的 §四接口清单里漏了这一项。

**没有它时 C 的表现**：管理员列表只显示当前登录管理员并提示缺少接口；“所有用户”批量
重置会为避免只重置一部分账号而中止；“全部管理员”范围同样中止。管理员的新建 / 删除
仍可正常使用（删除自身和最后一个管理员的保护不受影响）。

## 2. 连续登录失败与锁定

建议在 `include/model.h` 的 `account_info` 中新增字段（旧 JSON 缺字段时用默认值，保持兼容）：

```cpp
int failed_login_attempts = 0;
bool locked = false;
```

并在 `persistence.cpp` 的 `account_info` 序列化里读写这两个字段。

```cpp
// GradeSystem.h 公有区
bool is_locked(Role r, const std::string& id) const;
int failed_login_attempts(Role r, const std::string& id) const;

// 管理员解锁：清零失败计数并解除锁定；账号不存在返回 false。
bool unlock_account(Role r, const std::string& id);
```

`login()` 的行为需要改成：

1. 账号不存在：返回 `nullptr`。
2. `locked == true`：返回 `nullptr`，不再增加失败次数。
3. 密码错误：`failed_login_attempts` 加 1；达到 3 次时 `locked = true`；调用 `save()` 落盘；返回 `nullptr`。
4. 密码正确且未锁定：清零 `failed_login_attempts` 并继续现有的登录记录 / `save()` 流程。

这样三类角色共用 `login()`，`main.cpp` 不用改签名就能生效；`main.cpp` 现有提示语可以
继续使用，也可以顺便区分“已锁定”。

**C 已经做了什么**：管理员菜单“11. 账号安全 → 解锁账号”会调用
`unlock_account(Role, id)`；有 `is_locked()` 时会先显示当前锁定状态。C 不会自己保存
锁定状态，否则会与登录逻辑分叉。

**可选建议**：`reset_password()` 也可以顺手清零失败次数并解锁，避免管理员刚重置密码
账号却仍处于锁定状态；是否采用由 A 决定，C 的菜单仍有独立的“解锁账号”入口。

## 3. 清空日志 `clear_logs()`

```cpp
// 清空内存 logs_ 并立即 save()；不要自动追加新日志（C 会补一条清空记录）
bool clear_logs();
```

**C 的用法**：管理员确认后调用 `clear_logs()`，成功后调用
`append_log(admin_id, "管理员", "clear_logs", ...)` 再 `save()`，所以清空后保留一条
“谁在什么时候清空了日志”的审计记录。当前没有接口时，“9. 操作日志 → 清空日志”
会明确提示这一项。

## 4. 密码强度校验（衔接点）

C 已经在 `include/extra/security.h` 提供了：

```cpp
namespace extra {
class PasswordPolicy {
public:
    static std::string validate(const std::string& password);   // 合格返回空串，否则返回原因
    static std::string strength_label(const std::string& password); // 强 / 中 / 弱
    static const char* description();
};
}
```

策略：至少 8 位、同时包含字母和数字、不能含空白字符。管理员菜单里新建 / 重置 / 批量
重置密码已经使用它。

**A 需要接的**：在 `modify_password()`、`reset_password()`（以及适合的入库入口）里也调用
同一套校验，至少有两条路径：

- `modify_password(Role, id, oldpwd, newpwd)`：新密码不合格时返回 `false`，不要改动旧密码；
- `reset_password(Role, id, newpwd)`：新密码不合格时返回 `false`。

可以直接 `#include "extra/security.h"` 复用 C 的实现；如果 core 不希望依赖 extra 层，
把同样的规则搬进 core 也可以，但请保证两边规则一致。当前 B 的修改密码入口还允许 4 位
密码，最好一并更新提示。

## 5. 登录失败的提示（可选）

`main.cpp` 现在把“不存在 / 密码错 / 禁用”统一提示为登录失败。如果 A 想让锁定状态更直观，
可以在登录失败后调用 `is_locked(role, id)` 给出不同提示；不新增此逻辑也不影响锁定生效。

## 6. 接口之外的一条数据一致性观察（非阻塞）

当前 `remove_subject()` / `rename_subject()` 会同步学生历史成绩，但不会同步
`Teacher::subjects`。C 按“只调用既有公有接口”的原则没有偷偷改教师的任教科目的数据；
A 如果希望科目改名 / 强删后教师端也自动收敛，可以在上述两个方法里补一段对
`teachers_` 的 `subjects` 字段处理（或在接口清单里另加一个批量操作）。这是可选改进，
不影响 C 菜单的基本验收点。
