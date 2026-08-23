/*
 *日志系统实现
 *
 *该文件负责实现日志初始化、格式化写入、关闭等核心逻辑。
 *作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 *闲鱼号：tb43915564
 *修改日期：2026/5/24
 *项目已申请版权，请勿倒卖！
 */

#include "data/logger_sys/logger.hpp"

#include <cstring>

/* 静态成员定义 */
FILE *Logger::log_file_ = nullptr;
std::mutex Logger::log_mutex_;

/**
 * @brief 初始化日志系统，在工作区根目录创建 test.txt
 */
void init_logger()
{
    /* 若已初始化，先关闭旧文件句柄，避免泄漏 */
    if (Logger::log_file_ != nullptr)
    {
        std::fclose(Logger::log_file_);
        Logger::log_file_ = nullptr;
    }
    Logger::log_file_ = std::fopen("test.txt", "w");
    /* 打开失败不阻塞主流程，后续 write_log 通过空指针检查静默忽略 */
}

/**
 * @brief 关闭日志系统，刷新缓冲区并关闭文件
 */
void shutdown_logger()
{
    if (Logger::log_file_ != nullptr)
    {
        std::fflush(Logger::log_file_);
        std::fclose(Logger::log_file_);
        Logger::log_file_ = nullptr;
    }
}

/**
 * @brief 写入一条日志到文件
 * @param level:    日志级别字符串
 * @param module:   模块名称字符串
 * @param fmt:      printf 风格格式化字符串
 * @param ...:      可变参数列表
 *
 * 内部流程：生成时间戳 → 格式化用户消息 → 拼接完整行 → 加锁写文件
 * 日志未初始化或写入失败时静默忽略，不抛异常。
 */
void Logger::write_log(const char *level, const char *module, const char *fmt, ...)
{
    /* 日志未初始化或打开失败时静默忽略 */
    if (log_file_ == nullptr)
    {
        return;
    }

    char time_buffer[32] = {0};        /* 时间戳缓冲区 [YYYY-MM-DD HH:MM:SS.mmm] */
    char message_buffer[1024] = {0};   /* 用户格式化消息缓冲区 */
    char line_buffer[2048] = {0};      /* 完整日志行缓冲区 */
    struct timeval current_tv;
    struct tm local_time;

    /* 获取当前时间，精确到毫秒 */
    gettimeofday(&current_tv, nullptr);
    localtime_r(&current_tv.tv_sec, &local_time);

    /* 生成时间戳 [YYYY-MM-DD HH:MM:SS.mmm] */
    std::strftime(time_buffer, sizeof(time_buffer), "%Y-%m-%d %H:%M:%S", &local_time);
    int millisec = static_cast<int>(current_tv.tv_usec / 1000);

    /* 格式化用户消息 */
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(message_buffer, sizeof(message_buffer), fmt, args);
    va_end(args);

    /* 拼接完整日志行: [时间戳.毫秒] [级别] [模块] 消息 */
    int written = std::snprintf(line_buffer, sizeof(line_buffer),
                                "[%s.%03d] [%s] [%s] %s\n",
                                time_buffer, millisec, level, module, message_buffer);
    if (written < 0)
    {
        return;
    }

    /* 加锁写文件，保证多线程下每一行日志完整不交错 */
    {
        std::lock_guard<std::mutex> guard(log_mutex_);
        std::fprintf(log_file_, "%s", line_buffer);
        std::fflush(log_file_);
    }
}
