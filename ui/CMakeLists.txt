find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets)

add_executable(spring3_ui
    main.cpp
    login_dialog.cpp
    login_dialog.h
    main_window.cpp
    main_window.h
    ui_common.h
    tabs.h
    ranking_tab.cpp
    student_tabs.cpp
    teacher_tabs.cpp
    admin_tabs.cpp
)

# 之后界面里用 Q_OBJECT 写自定义信号槽不用再改这里
set_target_properties(spring3_ui PROPERTIES
    AUTOMOC ON
    WIN32_EXECUTABLE TRUE
)

target_include_directories(spring3_ui PRIVATE
    ${PROJECT_SOURCE_DIR}/include
    ${PROJECT_SOURCE_DIR}/src/business
)

target_link_libraries(spring3_ui PRIVATE
    t
    Qt6::Widgets
)
