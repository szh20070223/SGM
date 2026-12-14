#ifndef UI_H
#define UI_H
// ============================================================
//  ui.h —— 控制台交互小工具（B 负责，业务层内部使用）
//
//  统一处理：输入读取、EOF 保护、中英混排的列宽对齐。
//  注意：中文在控制台占 2 列，直接用 setw 会错位，所以这里自己算显示宽度。
// ============================================================

#include <cstddef>
#include <string>
#include <vector>

// 读一整行（去掉行尾 \r）；遇到 EOF 返回 false
bool read_line(std::string& out);

// 带提示读一行；空输入返回 false
bool ask_line(const std::string& prompt, std::string& out);

// 带默认值读一行：显示 [默认值]，直接回车保留默认值；EOF 返回 false
bool ask_line_default(const std::string& prompt, const std::string& def,
                      std::string& out);

// 带提示读整数 / 浮点；解析失败会重问，EOF 返回 false
bool ask_int(const std::string& prompt, int& out);
bool ask_double(const std::string& prompt, double& out);

// 打印带编号的选项，返回 1..options.size()；输入 0 或 EOF 返回 0（表示返回上级）
int choose_from(const std::string& title, const std::vector<std::string>& options);

// 等用户按回车
void pause();

// 是/否确认；直接回车取 default_yes；EOF 返回 false
bool ask_yes_no(const std::string& prompt, bool default_yes = true);

// 显示宽度（中文算 2 列）
std::size_t disp_width(const std::string& s);

// 按显示宽度补空格
std::string pad_right(const std::string& s, std::size_t width);
std::string pad_left(const std::string& s, std::size_t width);

// 保留 1 位小数
std::string fmt1(double v);

#endif // UI_H
