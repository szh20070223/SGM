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
    chart_widgets.cpp
    chart_widgets.h
    chart_tab.cpp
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

# Windows 下自动部署运行时：Qt DLL/插件 + MinGW 运行时都拷到 exe 旁边，
# 这样在 VS Code 的 CMake 插件里直接点 Run/Debug、或者双击 exe 都能跑，不依赖 PATH。
if(WIN32)
    get_filename_component(_s3_mingw_bin "${CMAKE_CXX_COMPILER}" DIRECTORY)
    add_custom_command(TARGET spring3_ui POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${_s3_mingw_bin}/libgcc_s_seh-1.dll"
            "${_s3_mingw_bin}/libstdc++-6.dll"
            "${_s3_mingw_bin}/libwinpthread-1.dll"
            "$<TARGET_FILE_DIR:spring3_ui>"
        COMMAND "$<TARGET_FILE_DIR:Qt6::Core>/windeployqt.exe"
            --no-translations
            --no-compiler-runtime
            --no-system-d3d-compiler
            --no-opengl-sw
            "$<TARGET_FILE:spring3_ui>"
        COMMENT "Deploying Qt runtime next to spring3_ui.exe"
    )
endif()
