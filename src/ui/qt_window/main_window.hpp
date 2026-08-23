/**
 * 主窗口类头文件
 *
 * 该文件负责声明主窗口：
 * 左侧 QLabel 显示图像、右侧四个功能按钮、底部 QStatusBar 显示状态，
 * 内部持有配方、检测结果、计数与工作线程 Worker，
 * 把检测放到 QThread 工作线程避免阻塞 UI。
 * 配方加载和数据库操作通过 application service 完成。
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/6/21
 * 项目已申请版权，请勿倒卖！ */

#ifndef MAIN_WINDOW_HPP
#define MAIN_WINDOW_HPP

#include <QMainWindow>                          /* 主窗口基类 */
#include <QLabel>                               /* 图像与结果显示 */
#include <QPushButton>                          /* 功能按钮 */
#include <QStatusBar>                           /* 底部状态栏 */
#include <QWidget>                              /* 中央控件 */
#include <QComboBox>                           /* 下拉框 */
#include <QLineEdit>                            /* 文本编辑框 */
#include <QThread>                              /* 工作线程 */
#include <QTimer>                               /* 预览定时器 */
#include <QDateTime>                              /* 日期时间，用于时钟显示 */
#include <QEvent>                               /* 事件类型 */
#include <QProgressDialog>                        /* OTA 升级进度对话框 */
#include <QDialog>                              /* 内联对话框（Recipe Sync） */
#include <QTabBar>                                /* Tab 标签栏 */
#include <QStackedWidget>                         /* 页面堆叠容器 */

#include "camera/v4l2_camera_provider.hpp"     /* V4L2 摄像头 */
#include "ui/preview_thread/camera_preview_worker.hpp"         /* 后台取帧对象 */

#include <string>                               /* std::string */
#include <opencv2/core.hpp>                     /* cv::Mat */

#include "core/recipe_parse/recipe.hpp"                      /* recipe_config */
#include "core/result.hpp"                      /* inspection_result */
#include "ui/inspection_thread/inspection_worker.hpp"             /* 工作线程对象 */
#include "application/recipe_service/recipe_service.hpp"       /* 配方加载服务 */
#include "application/history_service/history_service.hpp"      /* 历史查询服务 */
#include "io/io_controller.hpp"                                 /* IO 设备联动控制器 */
#include "ui/touch_keyboard/touch_keyboard.hpp"                  /* 触摸屏虚拟键盘 */
#include "system/ota/device_agent.hpp"                           /* OTA 设备代理 */
#include "system/health_monitor/health_monitor.hpp"              /* 健康巡检模块 */
#include "application/health_service/health_service.hpp"         /* 健康处置服务 */
#include "ui/result_page/result_page.hpp"           /* 结果详情页 */
#include "ui/log_page/log_page.hpp"                 /* 日志页 */

/* 主窗口尺寸常量（1024x600 对应 7 寸触摸屏） */
#define UI_WINDOW_X        0
#define UI_WINDOW_Y        0
#define UI_WINDOW_WIDTH    1024
#define UI_WINDOW_HEIGHT   600

/* 预览定时器间隔 (ms)，约 30fps */
#define PREVIEW_TIMER_INTERVAL_MS     33
/* 连续取帧失败次数阈值，超过后视为摄像头断开 */
#define PREVIEW_GRAB_FAILURE_MAX      3
/* 检测结果画面停留时间 (ms) */
#define RESULT_HOLD_MS                1000

/**
 * MainWindow - 主窗口
 */
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    /* 构造函数声明*/
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();  /* 析构函数声明 */

protected:
    /**
     * @brief 事件过滤器：监听操作员输入框的鼠标点击，触发虚拟键盘
     * @param obj 事件来源对象
     * @param event 事件指针
     * @return 不拦截事件，始终返回 false
     */
    bool eventFilter(QObject *obj, QEvent *event) override;

signals:
    /**
     * @brief 向工作线程发请求的信号：包含数据库路径、配方、灰度图、持久化图、操作员、班次和工单号
     * @param db_path 数据库路径
     * @param recipe 检测配方
     * @param gray 灰度图像
     * @param persist_image 持久化图像
     * @param operator_name 操作员名称
     * @param shift 班次，如 "day" / "night"
     * @param work_order 工单号，操作员手动输入
     */
    void start_inspection(const QString &db_path,
                          const recipe_config &recipe,
                          const cv::Mat &gray,
                          const cv::Mat &persist_image,
                          const QString &operator_name,
                          const QString &shift,
                          const QString &work_order);
    /* 向后台预览线程发请求的信号：打开摄像头并启动预览会话 */
    void request_preview_start();
    /* 向后台预览线程发请求的信号：关闭摄像头并结束预览会话 */
    void request_preview_stop();
    /* 向后台预览线程发请求的信号：拉取一帧最新预览 */
    void request_preview_frame();

private slots:
    /* 加载图片按钮点击槽 */
    void on_load_image_clicked();
    /* 执行检测按钮点击槽 */
    void on_run_inspection_clicked();
    /* 查看历史按钮点击槽 */
    void on_view_history_clicked();
    /* 切换配方按钮点击槽 */
    void on_switch_recipe_clicked();
    /* 接收工作线程结果的槽 */
    void on_inspection_finished(const inspection_execution_result &execution);
    /* 文件模式 / 摄像头模式切换按钮点击槽 */
    void on_toggle_mode_clicked();
    /* 预览定时器触发槽：每 PREVIEW_TIMER_INTERVAL_MS ms 向后台派发取帧请求 */
    void on_preview_tick();
    /* 后台摄像头会话启动完成后在 UI 线程内处理结果 */
    void on_preview_session_started(bool success);
    /* 后台取帧完成后在 UI 线程内处理结果 */
    void on_preview_frame_ready(bool success, const cv::Mat &frame);
    /* 摄像头意外断开后延迟弹窗（由 singleShot 触发，避免定时器回调重入） */
    void on_camera_disconnected();
    /* 检测结果停留 RESULT_HOLD_MS 后恢复实时预览（仅摄像头模式有效） */
    void on_resume_preview_timeout();
    /* 检查更新按钮点击槽 */
    void on_check_update_clicked();
    /* 配方同步按钮点击槽 */
    void on_recipe_sync_clicked();
    /* 分辨率下拉框切换槽 */
    void on_resolution_changed(const QString &resolution_text);
    /* 分辨率切换完成后重置失败计数并恢复预览定时器 */
    void on_resolution_session_started(bool success);
    /* 单文件传输完成回调：更新配方同步对话框状态 */
    void on_file_transfer_finished(bool success, const QString &message);
    /* 配方文件列表获取完成回调：更新下拉框 */
    void on_recipe_file_list_ready(const QStringList &files);
    /* OTA 状态变化回调：更新状态栏文字 */
    void on_ota_state_changed(int state, const QString &message);
    /* 发现新版本回调：弹窗询问用户是否升级 */
    void on_ota_update_available(const QString &new_version, const QString &notes);
    /* 升级完成回调：弹窗提示结果 */
    void on_ota_update_finished(bool success, const QString &message);
    /* 健康状态变化回调：更新工具栏状态指示器 */
    void on_health_status_changed(const QString &disk_status,
                                  int disk_usage_percent,
                                  bool network_online,
                                  bool watchdog_ok);
    /* 时钟定时器每秒触发：刷新时钟标签文字 */
    void on_clock_tick();
    /* Tab 标签切换槽：切换 QStackedWidget 当前页面 */
    void on_tab_changed(int index);

private:
    /* 初始化中央控件与布局 */
    void setup_ui();
    /* 初始化工具栏（操作员输入） */
    void setup_menu_bar();
    /* 启动并连线工作线程 */
    void setup_worker_thread();
    /* 创建 OTA 工作线程、代理对象并连线信号槽 */
    void setup_ota_thread();
    /* 创建健康巡检线程和对象 */
    void setup_health_monitor();
    /* 创建健康处置服务并连线信号 */
    void setup_health_service();
    /* 加载当前配方文件，失败时弹窗提示 */
    bool load_current_recipe();
    /* 在原图上绘制 NG 点位红框并刷新图像显示 */
    void render_image_with_overlay();
    /* 把检测结果文字写入 result_label_ */
    void render_result_text();
    /* 切换到摄像头模式：打开摄像头，启动预览定时器 */
    void start_camera_mode();
    /* 切换回文件模式：停止预览定时器，关闭并释放摄像头 */
    void stop_camera_mode();
    /* 创建后台预览线程与 worker，避免 UI 线程阻塞在取帧操作 */
    void setup_preview_worker();
    /* 停止后台预览线程并回收 worker */
    void teardown_preview_worker();
    /* 清除摄像头模式留下的图像与结果状态 */
    void reset_camera_state();
    /* 回退到文件模式的 UI 状态 */
    void revert_to_file_mode();
    /* 将预览帧刷新到图像显示区 */
    void update_preview_display(const cv::Mat &frame);

    /* ---- 业务状态 ---- */
    std::string recipe_path_;           /* 当前配方 JSON 路径 */
    std::string db_path_;               /* SQLite 数据库路径 */
    recipe_config recipe_;              /* 当前已加载配方 */
    bool recipe_loaded_;                /* 配方是否加载成功 */
    cv::Mat current_image_;             /* 当前加载的原图（BGR） */
    cv::Mat current_gray_;              /* 灰度版本供检测使用 */
    bool image_loaded_;                 /* 图片是否加载成功 */
    inspection_result last_result_;     /* 最近一次检测结果 */
    bool has_result_;                   /* 是否已有结果 */
    int ok_count_;                      /* OK 计数 */
    int ng_count_;                      /* NG 计数 */

    /* ---- application 服务 ---- */
    RecipeService recipe_service_;      /* 配方加载服务 */
    HistoryService history_service_;    /* 历史查询服务 */

    /* ---- IO 设备联动 ---- */
    IoController io_controller_;        /* GPIO 设备联动控制器 */

    /* ---- UI 控件 ---- */
    QTabBar *tab_bar_;                            /* Tab 标签栏（Main/Result/Log） */
    QStackedWidget *stacked_widget_;              /* 页面堆叠容器，持有 3 个页面 */
    QWidget *main_page_;                          /* Main 页面容器（page 0） */
    QLabel *image_label_;               /* 左侧图像显示区 */
    QLabel *result_label_;              /* 右侧结果文字显示区 */
    QPushButton *load_image_button_;    /* 加载图片按钮 */
    QPushButton *run_inspection_button_;/* 执行检测按钮 */
    QPushButton *view_history_button_;  /* 查看历史按钮 */
    QPushButton *switch_recipe_button_; /* 切换配方按钮 */
    QLineEdit *operator_edit_;          /* 操作员输入框 */
    QComboBox *shift_combo_;            /* 班次下拉框 day/night */
    QLineEdit *work_order_edit_;        /* 工单号输入框 */
    QPushButton *toggle_mode_button_;   /* 文件/摄像头模式切换按钮 */
    QComboBox *resolution_combo_;       /* 摄像头模式下图像区左上角分辨率下拉框 */

    /* ---- 工作线程 ---- */
    QThread *worker_thread_;            /* 检测工作线程 */
    InspectionWorker *worker_;          /* 工作线程对象 */

    /* ---- 摄像头相关 ---- */
    V4L2CameraProvider *camera_provider_;          /* 摄像头对象，nullptr=文件模式 */
    QTimer         *preview_timer_;                /* 预览定时器，间隔 PREVIEW_TIMER_INTERVAL_MS */
    QThread        *preview_thread_;               /* 后台取帧线程 */
    CameraPreviewWorker *preview_worker_;          /* 后台取帧对象 */
    bool            camera_mode_;                  /* true=摄像头模式，false=文件模式 */
    int             preview_grab_failure_count_;   /* 连续失败计数，阈值 PREVIEW_GRAB_FAILURE_MAX */
    bool            preview_request_in_flight_;    /* 防止后台请求堆积 */
    bool            preview_display_enabled_;      /* 检测期间不覆盖结果帧 */

    /* ---- 虚拟键盘 ---- */
    TouchKeyboard *touch_keyboard_;                /* 触摸屏虚拟键盘面板 */
    TouchKeyboard *work_order_keyboard_;          /* 工单号输入框虚拟键盘 */

    /* ---- OTA 升级 ---- */
    QThread *ota_thread_;               /* OTA 工作线程 */
    DeviceAgent *device_agent_;         /* OTA 代理对象 */
    QLabel *version_label_;             /* 版本号标签 */
    QPushButton *check_update_button_;  /* 检查更新按钮 */
    QPushButton *recipe_sync_button_;   /* 配方同步按钮 */
    QLabel *recipe_sync_status_label_;  /* 配方同步对话框状态标签，nullptr=对话框未显示 */
    QComboBox *recipe_sync_file_combo_;  /* 配方同步对话框文件选择下拉框，nullptr=对话框未显示 */
    QProgressDialog *ota_progress_;      /* OTA 升级脉冲进度对话框，nullptr=未显示 */

    /* ---- 健康状态 ---- */
    QThread *health_thread_;            /* 健康巡检工作线程 */
    HealthMonitor *health_monitor_;     /* 健康巡检对象 */
    HealthService *health_service_;     /* 健康处置服务层（磁盘清理/保存控制） */
    QLabel *disk_status_label_;         /* 磁盘状态文字标签 */
    QLabel *wifi_icon_label_;           /* WiFi 图标标签（绿色/红色） */
    QLabel *watchdog_status_label_;     /* 看门狗状态标签 */

    /* ---- 实时时钟 ---- */
    QLabel *clock_label_;              /* 工具栏实时时钟标签 */
    QTimer *clock_timer_;              /* 时钟刷新定时器（1 秒间隔） */

    /* ---- 多页面 ---- */
    ResultPage *result_page_;              /* 结果详情页 Widget */
    LogPage *log_page_;                    /* 日志页 Widget */
};

#endif /* MAIN_WINDOW_HPP */
