/*
 * 系统健康监控模块头文件
 *
 * 该文件声明 HealthMonitor 类，负责周期性巡检系统健康状态：
 * - 磁盘空间检测（df 命令解析）
 * - 网络连通性检查（ping 网关）
 * - 硬件看门狗喂狗（/dev/watchdog）
 * - 启动时 NTP 时间同步
 *
 * HealthMonitor 设计为 QObject 子类，通过 moveToThread 在独立工作线程中运行，
 * 避免定时巡检阻塞 UI 或 OTA 线程。
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/6/21
 * 项目已申请版权，请勿倒卖！
 */

#ifndef HEALTH_MONITOR_HPP
#define HEALTH_MONITOR_HPP

#include <QObject>                               /* Qt 对象基类 */
#include <QString>                               /* Qt 字符串 */
#include <QTimer>                                /* 巡检定时器 */
#include <string>                                /* std::string */

#include "core/shell_utils/shell_utils.hpp"       /* shell_utils::exec_command */

/* 健康巡检间隔（毫秒），30 秒 */
#define HEALTH_CHECK_INTERVAL_MS  30000
/* 磁盘使用率警告阈值 */
#define DISK_WARN_THRESHOLD       85
/* 磁盘使用率严重阈值 */
#define DISK_ERR_THRESHOLD        95
/* 看门狗设备路径 */
#define WATCHDOG_DEVICE_PATH      "/dev/watchdog"
/* 默认网关 IP */
#define DEFAULT_GATEWAY_IP        "192.168.1.1"
/* ping 超时秒数 */
#define PING_TIMEOUT_SECONDS      1
/* NTP 同步最大重试次数 */
#define NTP_MAX_RETRIES           3
/* NTP 默认服务器地址 */
#define DEFAULT_NTP_SERVER        "pool.ntp.org"

/**
 * HealthMonitor - 系统健康巡检器
 *
 * 使用方式：
 *  1. 构造后调用 moveToThread(QThread*) 迁移到工作线程
 *  2. 启动线程
 *  3. 调用 initialize() 打开看门狗、同步时间、启动定时器
 *  4. 监听 health_status_changed 信号获取巡检结果
 */
class HealthMonitor : public QObject
{
    Q_OBJECT

public:
    /**
     * @brief 构造健康监控器
     */
    HealthMonitor();

    /**
     * @brief 析构：停止定时器、安全关闭看门狗
     */
    ~HealthMonitor();

public slots:
    /**
     * @brief 初始化：打开看门狗、NTP 同步、启动巡检定时器
     * @return 无
     */
    void initialize();

    /**
     * @brief 执行一轮健康巡检：磁盘 → 网络 → 看门狗
     * 由 QTimer 每 30 秒触发，也可手动调用
     * @return 无
     */
    void run_health_check();

signals:
    /**
     * @brief 健康状态变化通知
     * @param disk_status 磁盘状态（"OK" / "WARN" / "ERR" / "UNKNOWN"）
     * @param disk_usage_percent 磁盘使用率百分比，-1 表示未知
     * @param network_online 网络是否在线
     * @param watchdog_ok 看门狗是否正常
     */
    void health_status_changed(const QString &disk_status,
                               int disk_usage_percent,
                               bool network_online,
                               bool watchdog_ok);

private:
    /**
     * @brief 检查磁盘使用率（解析 df 输出）
     * @return 使用率百分比（0~100），失败返回 -1
     */
    int check_disk_usage() const;

    /**
     * @brief 检查网络连通性（ping 网关）
     * @return 在线返回 true
     */
    bool check_network_online() const;

    /**
     * @brief 向看门狗写入心跳字符
     * @return 喂狗成功或无硬件返回 true，写入失败返回 false
     */
    bool feed_watchdog();

    /**
     * @brief 启动时执行一次 NTP 时间同步
     * @return 无
     */
    void sync_time();

    QTimer *health_timer_;          /* 健康巡检定时器 */
    int watchdog_fd_;               /* /dev/watchdog 文件描述符，-1=不可用 */
    std::string gateway_ip_;        /* 网络检查目标网关 IP */
    std::string ntp_server_;        /* NTP 服务器地址，从环境变量读取 */
};

#endif /* HEALTH_MONITOR_HPP */
