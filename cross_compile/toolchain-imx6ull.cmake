# toolchain-imx6ull.cmake - i.MX6ULL 交叉编译工具链文件
#
# 该文件定义交叉编译器、sysroot 路径和查找策略，
# 配合 CROSS_BUILD_CLI_ONLY 选项使用，让 CMake 能交叉编译 ARM 目标。
#
# 使用方式：
#   export IMX6ULL_SYSROOT=/opt/fsl-imx-x11/4.1.15-2.1.0/sysroots/cortexa7hf-neon-poky-linux-gnueabi
#   cmake -DCMAKE_TOOLCHAIN_FILE=../toolchain-imx6ull.cmake -DCROSS_BUILD_CLI_ONLY=ON ..
#
# 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
# 闲鱼号：tb43915564
# 修改日期：2026/6/11
# 项目已申请版权，请勿倒卖！

# 目标系统为 Linux ARM
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR arm)

# 编译器：使用主机 apt 安装的 arm-linux-gnueabihf-g++ 7.5
set(CMAKE_C_COMPILER   arm-linux-gnueabihf-gcc)
set(CMAKE_CXX_COMPILER arm-linux-gnueabihf-g++)

# 抑制 GCC 7.1 ARM ABI 参数传递变更的信息性提示（note），不影响编译结果
set(CMAKE_CXX_FLAGS_INIT "-Wno-psabi")

# sysroot 路径：从环境变量 IMX6ULL_SYSROOT 读取
# Poky SDK 安装后的典型值: /opt/fsl-imx-x11/4.1.15-2.1.0/sysroots/cortexa7hf-neon-poky-linux-gnueabi
if(DEFINED ENV{IMX6ULL_SYSROOT})
    set(CMAKE_SYSROOT $ENV{IMX6ULL_SYSROOT})
else()
    message(FATAL_ERROR "Environment variable IMX6ULL_SYSROOT is not set. "
        "Please set it to the Poky SDK sysroot path, e.g.:\n"
        "  export IMX6ULL_SYSROOT=/opt/fsl-imx-x11/4.1.15-2.1.0/sysroots/cortexa7hf-neon-poky-linux-gnueabi")
endif()

# 查找策略：库和头文件只在 sysroot 里找，可执行程序（如 moc）在主机找
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# 交叉编译 OpenCV 查找：将当前 cross_compile/ 目录加入模块搜索路径，
# 并使用自定义 FindOpenCV.cmake 从 sysroot 查找 ARM 版 OpenCV，
# 避免使用主机 OpenCVConfig.cmake（它指向 x86_64 库）。
# CMAKE_CURRENT_LIST_DIR代表的是当前.cmake文件存在的路径
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}")
set(OpenCV_DIR "OpenCV_DIR-NOTFOUND" CACHE PATH "Force Module mode for cross-compile" FORCE)

# 修复 Poky SDK sysroot 中 libpthread.so.0 与交叉编译器 glibc 的符号兼容性问题。
# sysroot 的 /lib/ 中 libpthread 和 libc 是损坏的符号链接，因此添加交叉编译器的
# lib 目录作为优先搜索路径，让链接器使用其兼容的 glibc 2.27 库文件。
set(CMAKE_EXE_LINKER_FLAGS_INIT "-static-libgcc -static-libstdc++ -Wl,--allow-shlib-undefined -Wl,--unresolved-symbols=ignore-in-shared-libs")
