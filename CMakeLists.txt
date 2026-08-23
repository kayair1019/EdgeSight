# CMakeLists.txt - CMake 构建配置文件
# 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
# 闲鱼号：tb43915564
# 修改日期：2026/6/22
# 项目已申请版权，请勿倒卖！ 
cmake_minimum_required(VERSION 3.10)
project(vision_demo LANGUAGES CXX)

# ---- 交叉编译选项 ----
# 当设置为 ON 时，仅构建 CLI 目标，跳过 Qt5 和 GUI 相关编译
option(CROSS_BUILD_CLI_ONLY "Cross-compile mode: build CLI only, skip Qt5 and GUI" OFF)

set(CMAKE_CXX_STANDARD 17)                  # 设置C++17标准
set(CMAKE_CXX_STANDARD_REQUIRED ON)         # 强制使用C++17
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)       # 生成compile_commands.json，方便代码编辑器使用

# ---- Qt5 配置（阶段五 HMI，交叉编译仅CLI时跳过，如果为off，则执行） ----
if(NOT CROSS_BUILD_CLI_ONLY)
    set(CMAKE_AUTOMOC ON)                       # 自动处理 Q_OBJECT 元对象编译
    set(CMAKE_AUTOUIC ON)                       # 自动处理 .ui 文件
    set(CMAKE_AUTORCC ON)                       # 自动处理 .qrc 资源文件
    find_package(Qt5 REQUIRED COMPONENTS Core Widgets)	# 查找 Qt5 核心模块和 Widgets 模块
endif()

# 查找线程库，供 test_logger 等使用 std::thread 的测试目标链接
find_package(Threads REQUIRED)

# 加入 videoio 支持 USB 摄像头采图
find_package(OpenCV REQUIRED COMPONENTS core imgproc imgcodecs videoio)

# 查找 SQLite3 头文件和库，兼容 Ubuntu 18.04 上较老版本的 CMake。
find_path(VISION_SQLITE3_INCLUDE_DIR sqlite3.h)
find_library(VISION_SQLITE3_LIBRARY sqlite3)

# 如果没有找到 SQLite3 的头文件或库，提示用户安装 libsqlite3-dev 包
if (NOT VISION_SQLITE3_INCLUDE_DIR OR NOT VISION_SQLITE3_LIBRARY)
	message(FATAL_ERROR "not exist sqlite3 ,please install libsqlite3-dev")
endif()

# 定义配方文件路径，编译时将其作为预处理器宏传递给代码
set(VISION_RECIPE_PATH "${CMAKE_SOURCE_DIR}/demo_recipe.json")

# 日志输出等级阈值：0=ERR, 1=WARN, 2=INFO, 3=DEBUG（默认输出全部）
# 修改引号内数值后重新编译即可生效
set(VISION_MAX_LOG_LEVEL "3")

# ---- shell 命令工具库（不依赖 Qt5，供 CLI 和 GUI 模块复用） ----
add_library(vision_shell_utils
	src/core/shell_utils/shell_utils.cpp
)
target_include_directories(vision_shell_utils PUBLIC src)

# ---- 数据处理库 ----
add_library(vision_data
	src/data/database_sys/record_repository.cpp
	src/data/image_sys/image_store.cpp
	src/data/csv_sys/csv_exporter.cpp
	src/data/logger_sys/logger.cpp
)
target_include_directories(vision_data PUBLIC src include ${VISION_SQLITE3_INCLUDE_DIR} ${OpenCV_INCLUDE_DIRS})
target_link_libraries(vision_data PUBLIC ${VISION_SQLITE3_LIBRARY} ${OpenCV_LIBS})
target_compile_definitions(vision_data PUBLIC
	VISION_MAX_LOG_LEVEL=${VISION_MAX_LOG_LEVEL}
)

# ---- 库文件 ----
add_library(vision_recipe
	src/core/recipe_parse/recipe.cpp
)
target_include_directories(vision_recipe PUBLIC src include)    # 公开头文件路径，供其他库和可执行文件使用
target_link_libraries(vision_recipe PUBLIC vision_data)

# 添加库
add_library(vision_cli_utils
	src/core/command_parse/cli_argument_utils.cpp
)
# 引入头文件路径
target_include_directories(vision_cli_utils PUBLIC src include)

add_library(vision_command_line
	src/core/command_parse/command_line.cpp
)
target_include_directories(vision_command_line PUBLIC src include ${OpenCV_INCLUDE_DIRS})
target_link_libraries(vision_command_line PUBLIC vision_cli_utils)

add_library(vision_detect_input
	src/core/detect_parse/detect_input_resolver.cpp
)
target_include_directories(vision_detect_input PUBLIC src include)

# 用于向指定目标vision_command_line库添加预处理器，在编译时该定义会被编译器识别为#define XXX
# private代表仅对当前目标有效，public对当前目标和链接它的目标都有效，interface仅对链接它的目标有效
# 宏名为 VISION_DEFAULT_RECIPE_PATH，值为${VISION_RECIPE_PATH}
target_compile_definitions(
	vision_command_line
	PRIVATE
	VISION_DEFAULT_RECIPE_PATH="${VISION_RECIPE_PATH}"
)

#--- 视觉检测引擎核心库 ----
add_library(vision_inspection
	src/core/inspection_core/inspection_engine.cpp
	src/core/inspection_core/rule_registry.cpp
	src/core/inspection_core/mean_gray_rule.cpp
	src/core/inspection_core/template_match_rule.cpp
	src/core/inspection_core/color_area_rule.cpp
	src/core/inspection_core/edge_contour_rule.cpp
	src/core/inspection_core/position_offset_rule.cpp
)
target_include_directories(vision_inspection PUBLIC src include ${OpenCV_INCLUDE_DIRS})
target_link_libraries(vision_inspection PUBLIC vision_recipe vision_data ${OpenCV_LIBS})

# ---- application 服务层 ----
add_library(vision_application
	src/application/recipe_service/recipe_service.cpp
	src/application/history_service/history_service.cpp
	src/application/inspection_service/inspection_service.cpp
)
target_include_directories(vision_application PUBLIC src include ${VISION_SQLITE3_INCLUDE_DIR} ${OpenCV_INCLUDE_DIRS})
target_link_libraries(vision_application PUBLIC vision_inspection vision_recipe vision_data)


# ---- 摄像头抽象层 ----
add_library(vision_capture
    src/camera/v4l2_camera_provider.cpp
)
target_include_directories(vision_capture PUBLIC src include ${OpenCV_INCLUDE_DIRS})
target_link_libraries(vision_capture PUBLIC vision_data ${OpenCV_LIBS})

# ---- IO 设备联动层 ----
if(NOT CROSS_BUILD_CLI_ONLY)
add_library(vision_io
    src/io/io_controller.cpp
)
target_include_directories(vision_io PUBLIC src include)
target_link_libraries(vision_io PUBLIC Qt5::Core PRIVATE vision_data)
endif()

# ---- 主程序 ----
add_executable(vision_demo src/main/main.cpp)
target_link_libraries(vision_demo PRIVATE vision_data vision_cli_utils vision_command_line vision_cli)
target_include_directories(vision_demo PRIVATE src include)
# 定义预处理器宏，将配方路径传递给代码，VISION_DEFAULT_RECIPE_PATH 将在代码中作为字符串使用
target_compile_definitions(
	vision_demo
	PRIVATE
	VISION_DEFAULT_RECIPE_PATH="${VISION_RECIPE_PATH}"
)

# ---- CLI handler 库 ----
add_library(vision_cli
	src/cli_handlers/command_handlers.cpp
)
target_include_directories(vision_cli PUBLIC src include ${OpenCV_INCLUDE_DIRS})
target_link_libraries(vision_cli PUBLIC vision_application vision_detect_input vision_command_line vision_data ${OpenCV_LIBS})
target_compile_definitions(vision_cli PUBLIC
	VISION_DEFAULT_RECIPE_PATH="${VISION_RECIPE_PATH}"
)

# ---- GUI 程序（交叉编译仅CLI时跳过） ----
if(NOT CROSS_BUILD_CLI_ONLY)
# vision_gui 可执行目标
add_executable(vision_gui
	src/ui/main_func/ui_main.cpp
	src/ui/qt_window/main_window.cpp
	src/ui/preview_thread/camera_preview_worker.cpp
	src/ui/history_inquire/history_dialog.cpp
	src/ui/inspection_thread/inspection_worker.cpp
	src/ui/image_trans/image_convert.cpp
	src/ui/result_page/result_page.cpp
	src/ui/log_page/log_page.cpp
	src/ui/touch_keyboard/touch_keyboard.cpp
	src/ui/ui_theme/ui_theme.cpp
	src/system/ota/device_agent.cpp
	src/system/health_monitor/health_monitor.cpp
	src/application/health_service/health_service.cpp
)
target_include_directories(vision_gui PRIVATE src include ${OpenCV_INCLUDE_DIRS})
target_link_libraries(vision_gui PRIVATE
	Qt5::Widgets
	vision_application
	vision_inspection
	vision_data
	vision_recipe
	vision_capture
	vision_io
	vision_shell_utils
	${OpenCV_LIBS}
)
target_compile_definitions(vision_gui PRIVATE
	VISION_DEFAULT_RECIPE_PATH="${VISION_RECIPE_PATH}"
)
endif()


