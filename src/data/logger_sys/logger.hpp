/*
 *日志系统头文件
 *
 *该文件负责声明 Logger 类与四个日志宏（LOG_PRINT_ERR / LOG_PRINT_WARN /
 *LOG_PRINT_INFO / LOG_PRINT_DEBUG），为项目提供统一的文件日志输出能力。
 *作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 *闲鱼号：tb43915564
 *修改日期：2026/5/24
 *项目已申请版权，请勿倒卖！
 */

#ifndef LOGGER_HPP
#define LOGGER_HPP

#include <cstdio>
#include <cstdarg>
#include <mutex>
#include <ctime>
#include <sys/time.h>

/**
 * @brief 初始化日志系统，在工作区根目录创建 test.txt
 */
void init_logger();

/**
 * @brief 关闭日志系统，刷新缓冲区并关闭文件
 */
void shutdown_logger();

/**
 * Logger - 内部日志写入实现类
 *
 * 提供静态方法 write_log，负责时间戳生成、格式化、加锁写文件。
 * 不直接对外暴露，仅由日志宏调用。
 */
class Logger
{
public:
    /**
     * @brief 写入一条日志到文件
     * @param level:    日志级别字符串（"ERR" / "WARN" / "INFO" / "DEBUG"）
     * @param module:   模块名称字符串
     * @param fmt:      printf 风格格式化字符串
     * @param ...:      可变参数列表
     */
    static void write_log(const char *level, const char *module, const char *fmt, ...);

    static FILE *log_file_;      /* 日志文件指针，nullptr 表示未初始化或打开失败 */
    static std::mutex log_mutex_; /* 写日志互斥锁，保证多线程安全 */
};

/*
 * 日志等级数值定义，供 VISION_MAX_LOG_LEVEL 比较使用。
 * 数值越小等级越高（越严重），默认不定义 VISION_MAX_LOG_LEVEL 则输出全部等级。
 */
#define LOG_LEVEL_ERR   0
#define LOG_LEVEL_WARN  1
#define LOG_LEVEL_INFO  2
#define LOG_LEVEL_DEBUG 3

/* 若未定义 VISION_MAX_LOG_LEVEL，则默认输出所有等级 */
#ifndef VISION_MAX_LOG_LEVEL
    #define VISION_MAX_LOG_LEVEL LOG_LEVEL_DEBUG
#endif

/* ---- 日志宏定义 ---- */

/**
 * LOG_PRINT_ERR - 输出错误级别日志
 * 仅当 VISION_MAX_LOG_LEVEL >= 0 时编译有效
 * @param module: 模块名称字符串
 * @param fmt:    printf 风格格式化字符串
 * @param ...:    可变参数
 */
#if VISION_MAX_LOG_LEVEL >= LOG_LEVEL_ERR
    #define LOG_PRINT_ERR(module, fmt, ...) \
        Logger::write_log("ERR", module, fmt, ##__VA_ARGS__)
#else
    #define LOG_PRINT_ERR(module, fmt, ...) ((void)0)
#endif

/**
 * LOG_PRINT_WARN - 输出警告级别日志
 * 仅当 VISION_MAX_LOG_LEVEL >= 1 时编译有效
 * @param module: 模块名称字符串
 * @param fmt:    printf 风格格式化字符串
 * @param ...:    可变参数
 */
#if VISION_MAX_LOG_LEVEL >= LOG_LEVEL_WARN
    #define LOG_PRINT_WARN(module, fmt, ...) \
        Logger::write_log("WARN", module, fmt, ##__VA_ARGS__)
#else
    #define LOG_PRINT_WARN(module, fmt, ...) ((void)0)
#endif

/**
 * LOG_PRINT_INFO - 输出信息级别日志
 * 仅当 VISION_MAX_LOG_LEVEL >= 2 时编译有效
 * @param module: 模块名称字符串
 * @param fmt:    printf 风格格式化字符串
 * @param ...:    可变参数
 */
#if VISION_MAX_LOG_LEVEL >= LOG_LEVEL_INFO
    #define LOG_PRINT_INFO(module, fmt, ...) \
        Logger::write_log("INFO", module, fmt, ##__VA_ARGS__)
#else
    #define LOG_PRINT_INFO(module, fmt, ...) ((void)0)
#endif

/**
 * LOG_PRINT_DEBUG - 输出调试级别日志
 * 仅当 VISION_MAX_LOG_LEVEL >= 3 时编译有效
 * @param module: 模块名称字符串
 * @param fmt:    printf 风格格式化字符串
 * @param ...:    可变参数
 */
#if VISION_MAX_LOG_LEVEL >= LOG_LEVEL_DEBUG
    #define LOG_PRINT_DEBUG(module, fmt, ...) \
        Logger::write_log("DEBUG", module, fmt, ##__VA_ARGS__)
#else
    #define LOG_PRINT_DEBUG(module, fmt, ...) ((void)0)
#endif

#endif /* LOGGER_HPP */
