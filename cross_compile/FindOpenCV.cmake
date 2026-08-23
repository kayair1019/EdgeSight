# FindOpenCV.cmake - 交叉编译模式下的 OpenCV 查找模块
#
# 该模块在 CMake Module 模式下工作，直接从 sysroot 中查找 ARM 版 OpenCV 头文件和库，
# 避免使用主机的 OpenCVConfig.cmake（它指向 x86_64 库，无法用于交叉编译）。
#
# 设置以下变量：
#   OpenCV_FOUND        - 是否找到 OpenCV
#   OpenCV_INCLUDE_DIRS - OpenCV 头文件目录
#   OpenCV_LIBS         - OpenCV 库列表
#   OpenCV_VERSION      - OpenCV 版本号
#
# 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
# 闲鱼号：tb43915564
# 修改日期：2026/6/11
# 项目已申请版权，请勿倒卖！

# 在 sysroot 中查找 OpenCV 头文件
find_path(OpenCV_INCLUDE_DIRS
    NAMES opencv2/opencv.hpp
    PATHS ${CMAKE_SYSROOT}/usr/include
    NO_DEFAULT_PATH
)

# 需要查找的 OpenCV 组件列表
set(_opencv_components core imgproc imgcodecs videoio)
set(OpenCV_LIBS "")
set(OpenCV_FOUND TRUE)

# 逐个查找每个组件的库文件
foreach(_comp ${_opencv_components})
    find_library(OpenCV_${_comp}_LIBRARY
        NAMES opencv_${_comp}
        PATHS ${CMAKE_SYSROOT}/usr/lib
        NO_DEFAULT_PATH
    )
    # 如果找到，添加到库列表；否则标记为未找到
    if(OpenCV_${_comp}_LIBRARY)
        list(APPEND OpenCV_LIBS ${OpenCV_${_comp}_LIBRARY})
    else()
        set(OpenCV_FOUND FALSE)
        message(WARNING "OpenCV component '${_comp}' not found in sysroot: ${CMAKE_SYSROOT}")
    endif()
endforeach()

# 验证结果并输出信息
if(OpenCV_FOUND AND OpenCV_INCLUDE_DIRS)
    set(OpenCV_VERSION "3.1.0")
    message(STATUS "Found OpenCV (cross-compile): headers at ${OpenCV_INCLUDE_DIRS}")
    foreach(_lib ${OpenCV_LIBS})
        message(STATUS "  - ${_lib}")
    endforeach()
else()
    message(FATAL_ERROR "OpenCV not found in sysroot: ${CMAKE_SYSROOT}\n"
        "Please ensure OpenCV ARM libraries are installed in the Poky SDK sysroot.")
endif()
