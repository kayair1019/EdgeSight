/*
 * IO 控制器头文件
 *
 * 该文件负责声明 IoController 类与 io_config 配置结构体，
 * 提供检测结果到物理设备（LED/蜂鸣器）的联动控制接口，
 * 以及 KEY0 按键触发检测的事件监听接口。
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/6/11
 * 项目已申请版权，请勿倒卖！
 */

#ifndef IO_CONTROLLER_HPP
#define IO_CONTROLLER_HPP

#include <QObject>
#include <QTimer>
#include <QSocketNotifier>

#include <functional>

/* sysfs 路径默认值 */
#define IO_LED_SYSFS_DEFAULT     "/sys/class/leds/sys-led/brightness"
#define IO_BUZZER_SYSFS_DEFAULT  "/sys/class/leds/beep/brightness"
#define IO_TRIGGER_INPUT_DEFAULT "/dev/input/event2"
#define IO_TRIGGER_KEY_DEFAULT   114

/* 状态机参数默认值 */
#define IO_NG_THRESHOLD_DEFAULT       5
#define IO_BUZZER_OFF_DELAY_MS       1000
#define IO_LED_BLINK_INTERVAL_MS      200

/**
 * io_config - IO 控制器配置结构体
 * @param led_sysfs_path     LED sysfs brightness 文件路径
 * @param buzzer_sysfs_path  蜂鸣器 sysfs brightness 文件路径
 * @param trigger_input_path 按键 input 设备路径
 * @param trigger_key_code   按键键码（Linux input event code）
 */
typedef struct {
    const char *led_sysfs_path;
    const char *buzzer_sysfs_path;
    const char *trigger_input_path;
    int trigger_key_code;
} io_config;

/**
 * IoController - GPIO 设备联动控制器
 *
 * 通过 sysfs leds 子系统控制 LED 和蜂鸣器输出，
 * 通过 QSocketNotifier 监听 input 设备实现按键触发。
 * 运行时自动检测 sysfs 路径，不存在则进入 mock 模式（仅打日志）。
 */
class IoController : public QObject
{
    Q_OBJECT

public:
    /**
     * @brief 构造 IO 控制器
     * @param config IO 配置，默认使用板端 sysfs 路径
     */
    IoController(const io_config &config = {
        IO_LED_SYSFS_DEFAULT,
        IO_BUZZER_SYSFS_DEFAULT,
        IO_TRIGGER_INPUT_DEFAULT,
        IO_TRIGGER_KEY_DEFAULT
    });

    /**
     * @brief 析构函数，关闭所有文件描述符
     */
    ~IoController();

    /**
     * @brief 初始化：打开 sysfs 文件描述符，失败不崩溃（mock 模式）
     * @return 始终返回 true（mock 模式也算初始化成功）
     */
    bool initialize();

    /**
     * @brief 检测结果为 OK 时调用：LED 灭，蜂鸣器关，连续 NG 计数清零
     */
    void on_result_ok();

    /**
     * @brief 检测结果为 NG 时调用：LED 亮，蜂鸣器响，达阈值时进入告警模式
     */
    void on_result_ng();

    /**
     * @brief 手动关闭所有输出设备（LED 灭，蜂鸣器停，退出告警模式）
     */
    void silence();

    /**
     * @brief 仅关闭输出设备（LED 灭，蜂鸣器停），不清零连续 NG 计数
     * 用于检测引擎异常时安全关闭物理输出，保留已有的连续 NG 状态
     */
    void silence_outputs();

    /**
     * @brief 获取当前连续 NG 计数
     * @return 连续 NG 次数
     */
    int get_consecutive_ng_count() const;

    /**
     * @brief 获取当前是否处于连续 NG 告警模式
     * @return true=告警模式，false=正常模式
     */
    bool is_alarm_mode() const;

    /**
     * @brief 启用 KEY0 按键触发监听
     * @return input fd 可用返回 true，否则返回 false
     */
    bool enable_trigger();

    /**
     * @brief 禁用 KEY0 按键触发监听
     */
    void disable_trigger();

signals:
    /**
     * @brief KEY0 按键按下时发射的信号
     */
    void trigger_pressed();

private slots:
    /**
     * @brief 蜂鸣器延时关闭定时器回调
     */
    void on_buzzer_off_timeout();

    /**
     * @brief LED 闪烁定时器回调（告警模式）
     */
    void on_led_blink_timeout();

    /**
     * @brief QSocketNotifier 回调：从 input fd 读取按键事件
     */
    void on_trigger_fd_ready();

private:
    /**
     * @brief 设置 LED 亮灭状态
     * @param on true=亮(brightness=1)，false=灭(brightness=0)
     */
    void set_led(bool on);

    /**
     * @brief 设置蜂鸣器开关状态
     * @param on true=响(brightness=1)，false=停(brightness=0)
     */
    void set_buzzer(bool on);

    /**
     * @brief 向 sysfs brightness 文件写入亮灭值（LED/蜂鸣器共用）
     * @param fd sysfs 文件描述符，-1 时进入 mock 模式仅打日志
     * @param device_name 设备名称，用于日志标识（如 "LED"、"buzzer"）
     * @param on true=写入 "1"（亮/响），false=写入 "0"（灭/停）
     */
    void write_sysfs_brightness(int fd, const char *device_name, bool on);

    /**
     * @brief 停止所有定时器并关闭输出
     */
    void stop_all_outputs();

    io_config config_;              /* IO 配置 */
    int led_fd_;                    /* LED sysfs 文件描述符，-1=mock */
    int buzzer_fd_;                 /* 蜂鸣器 sysfs 文件描述符，-1=mock */
    int trigger_fd_;                /* input 设备文件描述符，-1=mock */
    int consecutive_ng_count_;      /* 连续 NG 计数 */
    int ng_threshold_;              /* 连续 NG 告警阈值 */
    bool alarm_mode_;               /* 是否处于连续 NG 告警模式 */
    bool led_blink_state_;          /* LED 闪烁当前状态（true=亮） */
    bool initialized_;              /* initialize() 是否已调用，防重复初始化 */
    bool silence_applied_;          /* 长按 silence 是否已在本次按键周期内执行，防止 value=2 重复触发 */
    bool key_held_;                 /* 按键是否处于持续按下状态，防止长按期间 value=1 重复触发检测 */
    bool alarm_handled_;            /* 告警模式下按键是否已处理，防止告警中按键触发检测导致短鸣 */

    QTimer *buzzer_off_timer_;      /* 蜂鸣器延时关闭定时器 */
    QTimer *led_blink_timer_;       /* LED 闪烁定时器（告警模式） */
    QSocketNotifier *trigger_notifier_; /* input fd 监听器 */
};

#endif /* IO_CONTROLLER_HPP */
