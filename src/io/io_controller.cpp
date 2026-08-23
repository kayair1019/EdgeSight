/*
 * IO 控制器实现文件
 *
 * 该文件实现 IoController 类的输出联动逻辑：
 * 通过 sysfs leds 子系统写入 brightness 文件控制 LED 和蜂鸣器，
 * 使用 QTimer 实现蜂鸣器延时关闭和告警模式下 LED 闪烁。
 * 运行时自动检测 sysfs 路径可用性，不可用时进入 mock 模式。
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/6/11
 * 项目已申请版权，请勿倒卖！
 */

#include "io/io_controller.hpp"

#include <cerrno>
#include <fcntl.h>
#include <unistd.h>
#include <linux/input.h>

#include "data/logger_sys/logger.hpp"

/**
 * @brief 构造 IO 控制器，创建定时器以确保对象创建后即可安全调用状态机接口
 * @param config IO 配置
 */
IoController::IoController(const io_config &config)
    : QObject(nullptr),
      config_(config),                  /*IO配置初始化*/
      led_fd_(-1),                      /*LED文件描述符初始化*/
      buzzer_fd_(-1),                  /*蜂鸣器文件描述符初始化*/
      trigger_fd_(-1),                  /*触发器文件描述符初始化*/
      consecutive_ng_count_(0),         /*连续NG计数初始化*/
      ng_threshold_(IO_NG_THRESHOLD_DEFAULT), /*NG阈值初始化*/
      alarm_mode_(false),               /*告警模式初始化*/
      led_blink_state_(false),          /*LED闪烁状态初始化*/
      initialized_(false),              /*初始化标志初始化*/
      silence_applied_(false),          /*长按silence标志初始化*/
      key_held_(false),                 /*按键持续按下标志初始化*/
      alarm_handled_(false),            /*告警按键处理标志初始化*/
      trigger_notifier_(nullptr)        /*触发器通知初始化*/
{
    /* 构造函数中创建定时器，确保对象创建后即可安全调用状态机接口 */
    buzzer_off_timer_ = new QTimer(this);
    /* 设置成单次触发，定时器仅会触发一次 timeout */
    buzzer_off_timer_->setSingleShot(true);
    connect(buzzer_off_timer_, SIGNAL(timeout()), this, SLOT(on_buzzer_off_timeout()));

    led_blink_timer_ = new QTimer(this);
    connect(led_blink_timer_, SIGNAL(timeout()), this, SLOT(on_led_blink_timeout()));
}

/**
 * @brief 析构函数：停止定时器并关闭文件描述符
 */
IoController::~IoController()
{
    disable_trigger();
    stop_all_outputs();

    if (led_fd_ >= 0)
    {
        close(led_fd_);
    }
    if (buzzer_fd_ >= 0)
    {
        close(buzzer_fd_);
    }
    if (trigger_fd_ >= 0)
    {
        close(trigger_fd_);
    }
}

/**
 * @brief 初始化：打开 sysfs 文件，路径不存在时进入 mock 模式
 * @return 始终返回 true
 */
bool IoController::initialize()
{
    /* 幂等保护：防止重复调用导致 fd/timer 泄漏 */
    if (initialized_)
    {
        return true;
    }

    /* 打开 LED sysfs 文件，区分失败原因 */
    led_fd_ = open(config_.led_sysfs_path, O_WRONLY);
    if (led_fd_ < 0)
    {
        int open_errno = errno;
        /* 区分路径不存在和权限 denied，ENOENT 代表路径不存在 */
        if (open_errno == ENOENT)
        {
            LOG_PRINT_INFO("io", "IO mock mode: %s not found\n", config_.led_sysfs_path);
        }
        else if (open_errno == EACCES)
        {
            LOG_PRINT_ERR("io", "permission denied opening LED sysfs %s\n", config_.led_sysfs_path);
        }
        else
        {
            LOG_PRINT_ERR("io", "failed to open LED sysfs %s: errno=%d\n",
                          config_.led_sysfs_path, open_errno);
        }
    }

    /* 打开蜂鸣器 sysfs 文件，区分失败原因 */
    buzzer_fd_ = open(config_.buzzer_sysfs_path, O_WRONLY);
    if (buzzer_fd_ < 0)
    {
        int open_errno = errno;
        if (open_errno == ENOENT)
        {
            LOG_PRINT_INFO("io", "IO mock mode: %s not found\n", config_.buzzer_sysfs_path);
        }
        else if (open_errno == EACCES)
        {
            LOG_PRINT_ERR("io", "permission denied opening buzzer sysfs %s\n", config_.buzzer_sysfs_path);
        }
        else
        {
            LOG_PRINT_ERR("io", "failed to open buzzer sysfs %s: errno=%d\n",
                          config_.buzzer_sysfs_path, open_errno);
        }
    }

    /* 主动写入安全初始状态，防止上次崩溃残留 LED/蜂鸣器开启 */
    set_led(false);
    set_buzzer(false);

    /* 打开按键 input 设备，不存在则跳过触发监听 */
    trigger_fd_ = open(config_.trigger_input_path, O_RDONLY | O_NONBLOCK);
    if (trigger_fd_ < 0)
    {
        int open_errno = errno;
        if (open_errno == ENOENT)
        {
            LOG_PRINT_INFO("io", "IO mock mode: %s not found\n", config_.trigger_input_path);
        }
        else if (open_errno == EACCES)
        {
            LOG_PRINT_ERR("io", "permission denied opening trigger input %s\n", config_.trigger_input_path);
        }
        else
        {
            LOG_PRINT_ERR("io", "failed to open trigger input %s: errno=%d\n",
                          config_.trigger_input_path, open_errno);
        }
    }

    initialized_ = true;
    LOG_PRINT_INFO("io", "IoController initialized (led_fd=%d, buzzer_fd=%d, trigger_fd=%d)\n",
                   led_fd_, buzzer_fd_, trigger_fd_);
    return true;
}

/**
 * @brief 检测 OK 结果处理：退出告警模式，关闭输出，清零计数
 */
void IoController::on_result_ok()
{
    /* 退出告警模式 */
    alarm_mode_ = false;
    consecutive_ng_count_ = 0;

    /* 停止所有定时器和输出 */
    stop_all_outputs();

    LOG_PRINT_DEBUG("io", "on_result_ok: outputs silenced, NG count reset\n");
}

/**
 * @brief 检测 NG 结果处理：LED 亮，蜂鸣器响，达阈值时进入告警
 */
void IoController::on_result_ng()
{
    consecutive_ng_count_++;

    /* LED 常亮 */
    set_led(true);

    /* 蜂鸣器响 */
    set_buzzer(true);

    /* 检查是否达到连续 NG 告警阈值 */
    if (consecutive_ng_count_ >= ng_threshold_)
    {
        /* 仅在首次进入告警模式时启动 LED 闪烁，避免重复重置定时器导致闪烁节奏被打乱 */
        if (!alarm_mode_)
        {
            alarm_mode_ = true;
            alarm_handled_ = false;
            led_blink_state_ = true;
            led_blink_timer_->start(IO_LED_BLINK_INTERVAL_MS);
            /* 告警模式下蜂鸣器不自动关，持续响 */
            buzzer_off_timer_->stop();
        }

        LOG_PRINT_INFO("io", "continuous NG alarm (count=%d, threshold=%d)\n",
                       consecutive_ng_count_, ng_threshold_);
    }
    else
    {
        /* 非告警模式：蜂鸣器 1 秒后自动关 */
        buzzer_off_timer_->start(IO_BUZZER_OFF_DELAY_MS);

        LOG_PRINT_INFO("io", "on_result_ng: LED on, buzzer on (count=%d/%d)\n",
                       consecutive_ng_count_, ng_threshold_);
    }
}

/**
 * @brief 人工复位告警：退出告警模式，清零连续 NG 计数，关闭所有输出
 */
void IoController::silence()
{
    alarm_mode_ = false;
    consecutive_ng_count_ = 0;
    stop_all_outputs();

    LOG_PRINT_INFO("io", "silence: alarm reset, NG count cleared, outputs off\n");
}

/**
 * @brief 仅关闭输出设备，不清零连续 NG 计数（用于引擎异常时安全关闭物理输出）
 */
void IoController::silence_outputs()
{
    alarm_mode_ = false;
    stop_all_outputs();

    LOG_PRINT_INFO("io", "silence_outputs: outputs off, NG count preserved (%d)\n",
                   consecutive_ng_count_);
}

/**
 * @brief 获取连续 NG 计数
 * @return 当前连续 NG 次数
 */
int IoController::get_consecutive_ng_count() const
{
    return consecutive_ng_count_;
}

/**
 * @brief 获取是否处于告警模式
 * @return true=告警模式
 */
bool IoController::is_alarm_mode() const
{
    return alarm_mode_;
}

/**
 * @brief 蜂鸣器延时关闭回调（告警模式下跳过，防止误关）
 */
void IoController::on_buzzer_off_timeout()
{
    /* 告警模式下蜂鸣器应持续响，不执行关闭 */
    if (alarm_mode_)
    {
        return;
    }

    set_buzzer(false);
    LOG_PRINT_DEBUG("io", "buzzer auto-off after timeout\n");
}

/**
 * @brief LED 闪烁回调（仅告警模式下生效）
 */
void IoController::on_led_blink_timeout()
{
    /* 非告警模式下不执行闪烁 */
    if (!alarm_mode_)
    {
        return;
    }

    led_blink_state_ = !led_blink_state_;
    set_led(led_blink_state_);
}

/**
 * @brief QSocketNotifier 回调：从 input fd 读取按键事件，判断 KEY0 按下、长按或松开
 * 按下（value=1）：告警模式下直接 silence 不触发检测；正常模式下发射 trigger_pressed；
 * 长按（value=2）：首次调用 silence() 强制复位蜂鸣器和 LED，后续重复事件被 one-shot 过滤；
 * 松开（value=0）：重置 key_held_ 标志，允许下次按下重新触发检测
 */
void IoController::on_trigger_fd_ready()
{
    struct input_event ev;/*定义input_event结构体变量ev，用于存储按键事件*/
    ssize_t bytes = read(trigger_fd_, &ev, sizeof(ev));/*从trigger_fd_读取按键事件，存储在ev中*/
    if (bytes != sizeof(ev))/*判断读取的字节数是否等于ev的大小，不等于则返回*/
    {
        return;
    }

    /* 仅处理 EV_KEY 类型且为目标按键的事件 */
    if (ev.type != EV_KEY || ev.code != config_.trigger_key_code)
    {
        return;
    }

    /* value=1：按键按下 */
    if (ev.value == 1)
    {
        if (!key_held_)/*按键未处于持续按下状态*/
        {
            key_held_ = true;
            silence_applied_ = false;

            /* 告警模式下：按键直接 silence，不触发检测，避免 NG 结果导致短鸣 */
            if (alarm_mode_ && !alarm_handled_)
            {
                alarm_handled_ = true;
                silence_applied_ = true;
                LOG_PRINT_INFO("io", "KEY0 pressed in alarm: force silence (code=%d)\n", ev.code);
                silence();
            }
            /* 正常模式下：触发检测 */
            else
            {
                LOG_PRINT_INFO("io", "KEY0 trigger pressed (code=%d)\n", ev.code);
                emit trigger_pressed();
            }
        }
    }
    /* value=2：长按重复事件，仅首次调用 silence() 强制复位 */
    else if (ev.value == 2 && !silence_applied_)
    {
        silence_applied_ = true;
        key_held_ = true;
        LOG_PRINT_INFO("io", "KEY0 long press: force silence (code=%d)\n", ev.code);
        silence();
    }
    /* value=0：按键松开，重置所有按键状态标志 */
    else if (ev.value == 0)
    {
        key_held_ = false;
        alarm_handled_ = false;
    }
}

/**
 * @brief 启用 KEY0 按键触发监听，创建 QSocketNotifier 监听 input fd
 * @return input fd 可用返回 true，否则返回 false
 */
bool IoController::enable_trigger()
{
    if (trigger_fd_ < 0)
    {
        LOG_PRINT_INFO("io", "trigger input not available, trigger disabled\n");
        return false;
    }

    /* 防止重复创建导致 QSocketNotifier 泄漏 */
    if (trigger_notifier_ != nullptr)
    {
        return true;
    }

    /* 重新使能时重置按键状态标志，防止上次遗留的标志阻塞本次检测 */
    key_held_ = false;
    silence_applied_ = false;
    alarm_handled_ = false;

    /* 创建 QSocketNotifier 监听 input fd 可读事件 */
    trigger_notifier_ = new QSocketNotifier(trigger_fd_, QSocketNotifier::Read, this);
    connect(trigger_notifier_, SIGNAL(activated(int)), this, SLOT(on_trigger_fd_ready()));

    LOG_PRINT_INFO("io", "trigger listener enabled (fd=%d)\n", trigger_fd_);
    return true;
}

/**
 * @brief 禁用 KEY0 按键触发监听，销毁 QSocketNotifier
 */
void IoController::disable_trigger()
{
    if (trigger_notifier_ != nullptr)
    {
        delete trigger_notifier_;
        trigger_notifier_ = nullptr;
        LOG_PRINT_INFO("io", "trigger listener disabled\n");
    }
}

/**
 * @brief 设置 LED 亮灭（委托给 write_sysfs_brightness）
 * @param on true=亮，false=灭
 */
void IoController::set_led(bool on)
{
    write_sysfs_brightness(led_fd_, "led", on);
}

/**
 * @brief 设置蜂鸣器开关（委托给 write_sysfs_brightness）
 * @param on true=响，false=停
 */
void IoController::set_buzzer(bool on)
{
    write_sysfs_brightness(buzzer_fd_, "buzzer", on);
}

/**
 * @brief 向 sysfs brightness 文件写入亮灭值，LED 和蜂鸣器共用
 * @param fd sysfs 文件描述符，-1 时进入 mock 模式仅打日志
 * @param device_name 设备名称，用于日志标识
 * @param on true=写入 "1"，false=写入 "0"
 */
void IoController::write_sysfs_brightness(int fd, const char *device_name, bool on)
{
    /* mock 模式：fd 无效时仅打调试日志 */
    if (fd < 0)
    {
        LOG_PRINT_DEBUG("io", "mock: set_%s(%d)\n", device_name, on ? 1 : 0);
        return;
    }

    const char *value = on ? "1" : "0";
    /* lseek 回到文件起始位置，sysfs 文件必须从头写入 */
    if (lseek(fd, 0, SEEK_SET) < 0)
    {
        LOG_PRINT_ERR("io", "failed to lseek %s sysfs: errno=%d\n", device_name, errno);
        return;
    }
    /* 写入单个字节 "1" 或 "0" */
    if (write(fd, value, 1) != 1)
    {
        LOG_PRINT_ERR("io", "failed to write %s sysfs: errno=%d\n", device_name, errno);
    }
}

/**
 * @brief 停止所有定时器和输出设备
 */
void IoController::stop_all_outputs()
{
    /* 停止蜂鸣器定时器 */
    if (buzzer_off_timer_ != nullptr)
    {
        buzzer_off_timer_->stop();
    }

    /* 停止 LED 闪烁定时器 */
    if (led_blink_timer_ != nullptr)
    {
        led_blink_timer_->stop();
    }

    /* 关闭输出 */
    set_led(false);
    set_buzzer(false);
}
