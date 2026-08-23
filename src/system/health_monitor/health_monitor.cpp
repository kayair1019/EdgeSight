/*
 * 系统健康监控模块实现文件
 *
 * 该文件实现 HealthMonitor 的完整巡检逻辑：
 * - 磁盘空间检测（df 命令按行解析）
 * - 网络连通性检查（ping -c 1 -W 1 网关）
 * - 硬件看门狗喂狗（写入 "1"，仅析构时 magic close 写 "V"）
 * - 启动时 NTP 时间同步
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/6/21
 * 项目已申请版权，请勿倒卖！
 */

#include "system/health_monitor/health_monitor.hpp"

#include <sstream>      /* istringstream */
#include <vector>       /* vector */
#include <string>       /* std::string, std::to_string */
#include <cstdlib>      /* std::getenv */
#include <stdexcept>    /* std::invalid_argument, std::out_of_range */
#include <exception>    /* std::exception */
#include <fcntl.h>      /* open() */
#include <unistd.h>     /* write(), close() */

#include "data/logger_sys/logger.hpp"

/* ---- 构造函数 / 析构函数 ---- */

/**
 * @brief 构造健康监控器
 */
HealthMonitor::HealthMonitor()
    : QObject(nullptr)
    , health_timer_(nullptr)
    , watchdog_fd_(-1)
{
    /* 从环境变量获取网关 IP，默认 192.168.1.1 */
    const char *env_gw = std::getenv("VISION_GATEWAY_IP");
    if (env_gw != nullptr && env_gw[0] != '\0')
    {
        gateway_ip_ = env_gw;
    }
    else
    {
        gateway_ip_ = DEFAULT_GATEWAY_IP;
    }

    /* 从环境变量获取 NTP 服务器地址，默认 pool.ntp.org */
    const char *env_ntp = std::getenv("VISION_NTP_SERVER");
    if (env_ntp != nullptr && env_ntp[0] != '\0')
    {
        ntp_server_ = env_ntp;
    }
    else
    {
        ntp_server_ = DEFAULT_NTP_SERVER;
    }
}

/**
 * @brief 析构：先停止定时器，再安全关闭看门狗
 * 顺序很重要：必须先停止定时器防止在 close 后再次写入已关闭的 fd
 */
HealthMonitor::~HealthMonitor()
{
    /* 先停止定时器，防止 feed_watchdog 在 close 后被调用 */
    if (health_timer_ != nullptr)
    {
        health_timer_->stop();
    }

    /* 再安全关闭看门狗：写入 "V"（magic close）后 close */
    if (watchdog_fd_ >= 0)
    {
        write(watchdog_fd_, "V", 1);
        close(watchdog_fd_);
        watchdog_fd_ = -1;
    }
}

/* ---- 公共槽函数 ---- */

/**
 * @brief 初始化：打开看门狗、NTP 同步、启动巡检定时器
 */
void HealthMonitor::initialize()
{
    /* 尝试打开看门狗设备 */
    watchdog_fd_ = open(WATCHDOG_DEVICE_PATH, O_WRONLY);
    if (watchdog_fd_ < 0)
    {
        LOG_PRINT_INFO("HEALTH", "Watchdog not available, feeding disabled");
        watchdog_fd_ = -1;
    }
    else
    {
        LOG_PRINT_INFO("HEALTH", "Watchdog opened, will feed every %ds",
                       HEALTH_CHECK_INTERVAL_MS / 1000);
    }


    /* 创建健康巡检定时器 */
    health_timer_ = new QTimer(this);
    connect(health_timer_, SIGNAL(timeout()), this, SLOT(run_health_check()));
    health_timer_->start(HEALTH_CHECK_INTERVAL_MS);

    /* 启动后立即执行一次巡检 */
    run_health_check();
}

/**
 * @brief 执行一轮健康巡检：磁盘 → 网络 → 看门狗
 */
void HealthMonitor::run_health_check()
{
    /* 磁盘检查 */
    int disk_pct = check_disk_usage();
    QString disk_status;
    if (disk_pct < 0)
    {
        disk_status = "UNKNOWN";
        LOG_PRINT_WARN("HEALTH", "Disk check failed (df error or path not mounted)");
    }
    else if (disk_pct > DISK_ERR_THRESHOLD)
    {
        disk_status = "ERR";
        LOG_PRINT_ERR("HEALTH", "Disk usage critical: %d%%", disk_pct);
    }
    else if (disk_pct > DISK_WARN_THRESHOLD)
    {
        disk_status = "WARN";
        LOG_PRINT_WARN("HEALTH", "Disk usage high: %d%%", disk_pct);
    }
    else
    {
        disk_status = "OK";
    }

    /* 网络检查 */
    bool net_online = check_network_online();
    if (!net_online)
    {
        LOG_PRINT_WARN("HEALTH", "Network offline (gateway: %s)",
                       gateway_ip_.c_str());
    }

    /*时间同步*/
    sync_time();

    /* 看门狗喂狗 */
    bool wd_ok = feed_watchdog();

    /* 通知 UI */
    emit health_status_changed(disk_status, disk_pct, net_online, wd_ok);
}

/* ---- 私有方法 ---- */

/**
 * @brief 检查磁盘使用率（按行解析 df 输出）
 * @return 使用率百分比（0~100），失败返回 -1
 */
int HealthMonitor::check_disk_usage() const
{
    std::string output = shell_utils::exec_command("df /opt/platform 2>/dev/null");
    if (output.empty())
    {
        LOG_PRINT_ERR("HEALTH", "Disk check failed (df error or path not mounted)");
        return -1;
    }

    /* 按行分割，跳过标题行，取数据行 */
    std::istringstream iss(output);/*将字符串转换为输入流*/
    std::string line;
    /* 跳过第一行（标题），将输入流iss保存到line变量中 */
    if (!std::getline(iss, line))
    {
        LOG_PRINT_ERR("HEALTH", "Disk check failed (missing first line)");
        return -1;
    }
    /* 读取第二行（数据） */
    if (!std::getline(iss, line))
    {
        LOG_PRINT_ERR("HEALTH", "Disk check failed (missing second line)");
        return -1;
    }

    /* 按空白分割，取倒数第二列（Use% 列，如 "45%"） */
    std::istringstream line_stream(line);
    std::vector<std::string> cols;
    std::string col;
    while (line_stream >> col)
    {
        cols.push_back(col);
    }

    /* 至少需要 5 列（Filesystem Size Used Avail Use% Mounted） */
    if (cols.size() < 5)
    {
        LOG_PRINT_ERR("HEALTH", "Disk check failed (insufficient columns)");
        return -1;
    }

    /* 倒数第二列是 Use%，去掉末尾的 '%' 字符 */
    std::string pct_str = cols[cols.size() - 2];
    if (pct_str.empty() || pct_str.back() != '%')
    {
        LOG_PRINT_ERR("HEALTH", "Disk check failed (invalid percentage format)");
        return -1;
    }
    pct_str.pop_back(); /* 去掉 '%' */

    try
    {
        int pct = std::stoi(pct_str);/*将字符串转换为整数*/
        if (pct < 0 || pct > 100)
        {
            LOG_PRINT_ERR("HEALTH", "Disk check failed (invalid percentage value)");
            return -1;
        }
        return pct;
    }
    catch (const std::exception &)
    {
        LOG_PRINT_ERR("HEALTH", "Disk check failed (stoi exception)");
        return -1;
    }
}

/**
 * @brief 检查网络连通性（ping 网关，超时 1 秒）
 * @return 在线返回 true
 */
bool HealthMonitor::check_network_online() const
{
    std::string cmd = "ping -c 1 -W " + std::to_string(PING_TIMEOUT_SECONDS)
        + " " + gateway_ip_ + " >/dev/null 2>&1";
    return shell_utils::exec_command_code(cmd) == 0;
}

/**
 * @brief 向看门狗写入心跳字符 "1"（非 magic close）
 * @return 喂狗成功或无硬件返回 true，写入失败返回 false
 */
bool HealthMonitor::feed_watchdog()
{
    if (watchdog_fd_ < 0)
    {
        return true; /* 无硬件，视为正常 */
    }
    /* 写入 "1" 告知内核应用仍存活（不用 "V"，"V" 是 magic close） */
    if (write(watchdog_fd_, "1", 1) < 0)
    {
        LOG_PRINT_WARN("HEALTH", "Watchdog feed failed");
        return false;
    }
    return true;
}

/**
 * @brief 启动时执行 NTP 时间同步，最多重试 NTP_MAX_RETRIES 次
 * 失败仅写日志，不阻塞主流程
 */
void HealthMonitor::sync_time()
{
    std::string cmd = "ntpdate -u " + ntp_server_ + " >/dev/null 2>&1";
    /* 最多重试 NTP_MAX_RETRIES 次，应对网络抖动导致单次失败 */
    for (int attempt = 1; attempt <= NTP_MAX_RETRIES; ++attempt)
    {
        int ret = shell_utils::exec_command_code(cmd);
        if (ret == 0)
        {
            LOG_PRINT_INFO("HEALTH", "NTP sync to %s completed (attempt %d/%d)",
                           ntp_server_.c_str(), attempt, NTP_MAX_RETRIES);
            return;
        }
        LOG_PRINT_WARN("HEALTH", "NTP sync attempt %d/%d failed",
                       attempt, NTP_MAX_RETRIES);
 
    }
    LOG_PRINT_ERR("HEALTH", "NTP sync failed after %d attempts, system time may be inaccurate",
                  NTP_MAX_RETRIES);
}
