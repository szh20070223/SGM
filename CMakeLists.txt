cmake_minimum_required(VERSION 3.16)

project(spring3 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

# 源码统一 UTF-8（无 BOM）；MSVC 不指定 /utf-8 会把中文当成本地代码页，
# 这里显式设置，保证 A/B/C 的中文字符串在 MSVC 下也能正确编译。
if(MSVC)
    add_compile_options(/utf-8)
endif()

add_library(nlohmann_json INTERFACE)

target_include_directories(nlohmann_json INTERFACE
    ${PROJECT_SOURCE_DIR}/third_party
)

add_library(t STATIC
    src/GradeSystem.cpp
    src/persistence.cpp
    src/utils.cpp
    src/user.cpp
    # ---- 业务层（B）----
    src/business/ranking.cpp
    src/business/stats.cpp
    src/business/ui.cpp
    src/business/biz_common.cpp
    src/business/student_menu.cpp
    src/business/teacher_menu.cpp
    src/business/export.cpp
    # ---- 扩展层（C）----
    src/extra/admin_menu.cpp
    src/extra/admin_data_menu.cpp
    src/extra/admin_io_menu.cpp
    src/extra/import_export.cpp
    src/extra/visualize.cpp
    src/extra/backup.cpp
    src/extra/security.cpp
    src/extra/log_center.cpp
)

target_include_directories(t PUBLIC
    ${PROJECT_SOURCE_DIR}/include
    # B 的 ranking.h / stats.h / biz_common.h / ui.h 在 src/business 下
    ${PROJECT_SOURCE_DIR}/src/business
)

target_link_libraries(t PRIVATE
    nlohmann_json
)

add_executable(spring3
    src/main.cpp
)

target_link_libraries(spring3 PRIVATE
    t
)

# ---- 可选：Qt 界面版（默认关闭，不影响纯控制台构建）----
# 用法：cmake -S . -B build-ui -G "MinGW Makefiles" -DS3_BUILD_UI=ON
#       -DCMAKE_PREFIX_PATH=E:/1/Qt/6.8.3/mingw_64
#       -DCMAKE_CXX_COMPILER=E:/1/Qt/Tools/mingw1310_64/bin/g++.exe
# 注意：Qt 6.8 官方 MinGW 包是 MSVCRT 构建，必须配 Qt 自带的 MinGW 13.1.0，
#       不能和 E:\mingw64 的 UCRT g++ 15.2 混用（堆跨 CRT 会随机崩溃）。
option(S3_BUILD_UI "构建 Qt 界面版 spring3_ui（需要 Qt 6 Widgets）" OFF)
if(S3_BUILD_UI)
    add_subdirectory(ui)
endif()