/*
 * 主窗口类实现文件
 *
 * 该文件实现主窗口的全部业务逻辑：
 *  - 启动时通过 application service 加载默认配方、初始化数据库
 *  - 加载本地图片、执行检测（工作线程通过 InspectionService）、绘制 NG 红框
 *  - 弹出历史记录对话框（通过 HistoryService 查询）
 *  - 切换配方 JSON（通过 RecipeService）
 *  - 支持文件模式与 USB 摄像头模式的切换
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/7/4
 * 项目已申请版权，请勿倒卖！
 */

#include "ui/qt_window/main_window.hpp"          /* 本模块接口 */

#include <QHBoxLayout>                          /* 水平布局 */
#include <QVBoxLayout>                          /* 垂直布局 */
#include <QLabel>                               /* 文本标签 */
#include <QMenuBar>                             /* 菜单栏 */
#include <QToolBar>                             /* 工具栏 */
#include <QFileDialog>                          /* 选文件对话框 */
#include <QPixmap>                              /* 像素图 */
#include <QIcon>                                /* 图标 */
#include <QMessageBox>                          /* 消息弹窗 */

#include <opencv2/imgproc.hpp>                  /* cv::cvtColor、cv::rectangle */
#include <opencv2/imgcodecs.hpp>                /* cv::imread */

#include "ui/image_trans/image_convert.hpp"                 /* mat_to_qimage */
#include "ui/history_inquire/history_dialog.hpp"            /* 历史记录对话框 */

#include "camera/v4l2_camera_provider.hpp"     /* V4L2CameraProvider */

#include <cstdlib>                             /* std::getenv */
#include <fstream>                             /* std::ifstream 读取版本号 */
#include <unistd.h>                            /* access() 文件存在性检查 */

#include "data/logger_sys/logger.hpp"                      /* LOG_PRINT_ERR */
#include "ui/ui_theme/ui_theme.hpp"                          /* 主题颜色常量与图标绘制 */

/**
 * MainWindow 构造函数：初始化窗口、布局、菜单、配方、数据库与工作线程
 * @param parent: 父窗口指针，默认为 nullptr
 */
MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent),
      recipe_path_(VISION_DEFAULT_RECIPE_PATH),  /* 配方路径 */
      db_path_("vision_records.db"),            /* 数据库路径 */
      recipe_loaded_(false),                    /* 配方加载标志 */
      image_loaded_(false),                     /* 图像加载标志 */
      has_result_(false),                       /* 检测结果标志 */
      ok_count_(0),                             /* 正品数量 */
      ng_count_(0),                             /* 不良数量 */
      image_label_(nullptr),                    /* 图像标签 */
      result_label_(nullptr),                   /* 结果标签 */
      load_image_button_(nullptr),              /* 加载图片按钮 */
      run_inspection_button_(nullptr),          /* 执行检测按钮 */
      view_history_button_(nullptr),            /* 查看历史按钮 */
      switch_recipe_button_(nullptr),           /* 切换配方按钮 */
      operator_edit_(nullptr),                 /* 操作员编辑框 */
      toggle_mode_button_(nullptr),            /* 文件/摄像头切换按钮 */
      resolution_combo_(nullptr),               /* 分辨率下拉框初始为空 */
      worker_thread_(nullptr),                  /* 工作线程 */
      worker_(nullptr),                          /* 工作线程对象 */
      camera_provider_(nullptr),                 /* 摄像头数据源初始为空 */
      preview_timer_(nullptr),                   /* 定时器初始为空 */
      preview_thread_(nullptr),                  /* 后台预览线程初始为空 */
      preview_worker_(nullptr),                  /* 后台预览对象初始为空 */
      camera_mode_(false),                       /* 默认文件模式 */
      preview_grab_failure_count_(0),            /* 连续取帧失败计数初始为 0 */
      preview_request_in_flight_(false),         /* 默认没有后台抓帧请求 */
      preview_display_enabled_(false),           /* 默认不接收摄像头预览帧 */
      shift_combo_(nullptr),                   /* 班次下拉框初始为空 */
      work_order_edit_(nullptr),               /* 工单号输入框初始为空 */
      work_order_keyboard_(nullptr),           /* 工单号虚拟键盘初始为空 */
      touch_keyboard_(nullptr),                   /* 虚拟键盘初始为空 */
      ota_thread_(nullptr),                       /* OTA 工作线程初始为空 */
      device_agent_(nullptr),                     /* OTA 代理对象初始为空 */
      version_label_(nullptr),                    /* 版本号标签初始为空 */
      check_update_button_(nullptr),              /* 检查更新按钮初始为空 */
      recipe_sync_button_(nullptr),               /* 配方同步按钮初始为空 */
      recipe_sync_status_label_(nullptr),          /* 配方同步状态标签初始为空 */
      recipe_sync_file_combo_(nullptr),            /* 配方同步文件下拉框初始为空 */
      ota_progress_(nullptr),                     /* OTA 进度对话框初始为空 */
      health_thread_(nullptr),                    /* 健康巡检线程初始为空 */
      health_monitor_(nullptr),                   /* 健康巡检对象初始为空 */
      health_service_(nullptr),                   /* 健康处置服务初始为空 */
      disk_status_label_(nullptr),                /* 磁盘状态标签初始为空 */
      wifi_icon_label_(nullptr),                  /* WiFi 图标标签初始为空 */
      watchdog_status_label_(nullptr),            /* 看门狗状态标签初始为空 */
      tab_bar_(nullptr),                          /* 页面切换栏*/
      stacked_widget_(nullptr),                  /* 页面切换控件初始为空 */
      main_page_(nullptr),                        /* 主页面初始为空 */
      result_page_(nullptr),                      /* 检测结果页面初始为空 */
      log_page_(nullptr),                         /* 日志页面初始为空 */
      clock_label_(nullptr),                      /* 实时时钟标签初始为空 */
      clock_timer_(nullptr)                       /* 时钟定时器初始为空 */
{
    /* 环境变量可覆盖编译期默认配方路径，便于板端部署时指定配方位置 */
    const char *env_recipe = std::getenv("VISION_RECIPE_PATH");
    if (env_recipe != nullptr)
    {
        recipe_path_ = env_recipe;
    }

    /* 设置窗口几何信息*/
    this->setGeometry(UI_WINDOW_X, UI_WINDOW_Y, UI_WINDOW_WIDTH, UI_WINDOW_HEIGHT);

    /* 主窗口深色背景 */
    this->setStyleSheet(QString::fromUtf8(
        "QMainWindow { background-color: " THEME_BG "; }"));


    /* 构建中央控件 */
    setup_ui();
    /* 构建菜单栏 */
    setup_menu_bar();
    /* 启动工作线程并连线 */
    setup_worker_thread();
    /* 创建 OTA 工作线程并连线 */
    setup_ota_thread();

    /* 创建健康巡检线程*/
    setup_health_monitor();

    /* 初始化 IO 设备联动（LED/蜂鸣器/按键），sysfs 不存在时自动 mock */
    io_controller_.initialize();
    /* 启用 KEY0 按键触发检测，按键按下时发射 trigger_pressed 信号 */
    io_controller_.enable_trigger();
    /* 连接 KEY0 触发信号到检测流程 */
    connect(&io_controller_, SIGNAL(trigger_pressed()),
            this, SLOT(on_run_inspection_clicked()));

    /* 启动时尝试加载默认配方（通过 RecipeService） */
    load_current_recipe();
    /* 创建健康处置服务（必须在 load_current_recipe() 之后，recipe_ 已赋值） */
    if (recipe_loaded_)
    {
        setup_health_service();
    }
    /* 启动时通过 HistoryService 初始化数据库，失败时提前提示 */
    service_status init_status = history_service_.initialize_repository(db_path_);
    if (!init_status.success)
    {
        statusBar()->showMessage(QString::fromUtf8("Warning: database initialization failed, records cannot be saved"));
    }

    /* 状态栏深色主题样式 */
    statusBar()->setStyleSheet(QString::fromUtf8(
        "QStatusBar { background-color: " THEME_TITLE_BAR "; color: " THEME_TEXT "; }"));

    /* 启动后 5 秒延迟自检：检查 version.txt 和 demo_recipe.json 是否存在，
     * 失败时自动回滚到 .bak 版本 ，single shot函数表示5秒后执行大括号的内容
     *invokeMethod函数表示跨线程调用，调用此函数时，执行device_agent_所在线程
     * 的run_self_check方法
     */
    QTimer::singleShot(5000, this, [this]() {
        QMetaObject::invokeMethod(device_agent_, "run_self_check",
                                  Qt::QueuedConnection);
    });

    /* 初始状态栏提示 */
    statusBar()->showMessage(QString::fromUtf8("Ready"));
}



/**
 * MainWindow 析构函数：停止工作线程并释放 Worker 对象
 * 该函数会在删除主窗口对象时调用
 */
MainWindow::~MainWindow()
{
    /* OTA 线程清理：对齐 worker_thread_ 的清理模式，避免 device_agent_ 内存泄漏 */
    if (ota_thread_ != nullptr)
    {
        /* 断开 device_agent_ → MainWindow 的信号，防止析构期间回传 */
        if (device_agent_ != nullptr)
        {
            disconnect(device_agent_, nullptr, this, nullptr);
            /* 断开 finished → deleteLater，避免与手动 delete 冲突 */
            disconnect(ota_thread_, nullptr, device_agent_, nullptr);
        }
        ota_thread_->quit();
        ota_thread_->wait(5000);
        /* 线程已退出，手动释放 device_agent_（deleteLater 已失效） */
        if (device_agent_ != nullptr)
        {
            delete device_agent_;
            device_agent_ = nullptr;
        }
        delete ota_thread_;
        ota_thread_ = nullptr;
    }

    /* 停止健康巡检线程并手动清理（不能用 finished->deleteLater，
     * 因为 finished 时线程事件循环已退出，deleteLater 无法被处理） */
    if (health_thread_ != nullptr && health_thread_->isRunning())
    {
        /* 先断开信号，防止析构期间健康状态回传 */
        if (health_monitor_ != nullptr)
        {
            disconnect(health_monitor_, nullptr, this, nullptr);
        }
        health_thread_->quit();
        health_thread_->wait(3000);
    }
    /* 清理健康处置服务（须在 health_monitor_ disconnect 之后、delete 之前） */
    if (health_service_ != nullptr)
    {
        delete health_service_;
        health_service_ = nullptr;
    }
    if (health_monitor_ != nullptr)
    {
        delete health_monitor_;
        health_monitor_ = nullptr;
    }

    /* 先保存指针到局部变量，因为 teardown 会置空成员，
     * 必须在置空前保留指针才能对线程执行同步 wait */
    QThread *preview_thread = preview_thread_;
    CameraPreviewWorker *preview_worker = preview_worker_;

    /* 若后台预览线程仍在运行，先发停止信号并断开连接，避免析构期间仍有帧回调回主线程 */
    teardown_preview_worker();

    /* teardown 现在是异步的，但析构期间必须确保线程完全退出，
     * 否则 finished 信号的 lambda 会访问已销毁的 this，导致 undefined behavior */
    if (preview_thread != nullptr)
    {
        /* 断开 finished 信号与 teardown lambda 的连接，
         * 避免 wait() 处理事件队列时 lambda 先释放对象，析构函数再次释放导致 double-free */
        disconnect(preview_thread, nullptr, this, nullptr);
        preview_thread->wait(5000); /* 最多等 5 秒，摄像头 close 后 select 应立即返回 */
        if (preview_worker != nullptr)
        {
            delete preview_worker;
            preview_worker = nullptr;
        }
        delete preview_thread;
        preview_thread = nullptr;
    }
    /* 同步更新成员变量，避免后续代码误用已释放的指针 */
    preview_thread_ = nullptr;
    preview_worker_ = nullptr;

    /* worker_ 由析构函数手动释放，先断开 finished()->deleteLater() 避免重复销毁 */
    if (worker_thread_ != nullptr && worker_ != nullptr)
    {
        disconnect(worker_thread_, nullptr, worker_, nullptr);
    }

    /* 优雅退出工作线程 */
    if (worker_thread_ != nullptr)
    {
        worker_thread_->quit();     /* 请求工作线程退出 */
        worker_thread_->wait();     /* 等待工作线程退出 */
    }
    /* worker_ 所在线程已退出，deleteLater 的事件无法被已停止的线程处理，
     * 需要在主线程手动释放，避免内存泄漏 */
    if (worker_ != nullptr)
    {
        delete worker_;
        worker_ = nullptr;
    }
    /* 若处于摄像头模式，停止定时器并关闭摄像头 */
    if (preview_timer_ != nullptr)
    {
        preview_timer_->stop();
    }
    /* 停止时钟刷新定时器 */
    if (clock_timer_ != nullptr)
    {
        clock_timer_->stop();
    }
    if (camera_provider_ != nullptr)
    {
        camera_provider_->close_camera();
        delete camera_provider_;
        camera_provider_ = nullptr;
    }
}


/**
 * @brief 创建后台预览线程与 worker
 * @param 无
 * @return 无
 */
void MainWindow::setup_preview_worker()
{
    /* qRegisterMetaType<cv::Mat> 在 ui_main.cpp 中 QApplication 构造后统一注册，此处不重复 */
    preview_thread_ = new QThread(this);
    preview_worker_ = new CameraPreviewWorker(camera_provider_);/* 创建摄像头预览工作线程对象 */
    preview_worker_->moveToThread(preview_thread_);

    /* 摄像头对象已移交给 worker 独占访问，主窗口不再持有指针，摄像头关闭完全由 worker 线程负责 */
    camera_provider_ = nullptr;

    /*UI线程发送预览信号给后台预览线程打开摄像头*/
    connect(this, SIGNAL(request_preview_start()),
            preview_worker_, SLOT(start_preview_session()));

    /*UI线程发送预览信号给后台预览线程关闭摄像头*/        
    connect(this, SIGNAL(request_preview_stop()),
            preview_worker_, SLOT(stop_preview_session()));

    /*UI线程发送预览信号给后台预览线程抓取一帧图像*/
    connect(this, SIGNAL(request_preview_frame()),
            preview_worker_, SLOT(grab_preview_frame()));

    /*后台预览线程发送信号给UI线程，通知摄像头会话已启动*/
    connect(preview_worker_, SIGNAL(preview_session_started(bool)),
            this, SLOT(on_preview_session_started(bool)));

    /*后台预览线程发送信号给UI线程，通知预览帧已准备好*/
    connect(preview_worker_, SIGNAL(preview_frame_ready(bool,cv::Mat)),
            this, SLOT(on_preview_frame_ready(bool,cv::Mat)));

    /* 分辨率切换完成后重置失败计数并恢复预览定时器 */
    connect(preview_worker_, SIGNAL(resolution_changed(bool)),
            this, SLOT(on_resolution_session_started(bool)));
    /* 启动后台预览线程 */
    preview_thread_->start();
}

/**
 * @brief 停止后台预览线程并回收 worker
 *
 * 采用异步清理策略：通过 request_preview_stop 信号让 worker 在自己的线程中关闭摄像头，
 * 使阻塞在 V4L2 select() 的 read_frame() 立即返回错误，线程随后退出。
 * 通过 finished 信号异步释放资源，避免 wait() 阻塞 UI 线程导致界面卡死。
 *
 * @param 无
 * @return 无
 */
void MainWindow::teardown_preview_worker()
{
    preview_request_in_flight_ = false;
    preview_display_enabled_ = false;

    /* 后台预览线程未创建或已清理时直接返回，
     * 仅检查 preview_thread_ 即可，因为异步清理期间 thread 已为 nullptr 但 worker 可能仍非空 */
    if (preview_thread_ == nullptr)
    {
        return;
    }

    /* 先请求 worker 在后台线程中关闭摄像头（QueuedConnection），
     * worker 收到信号后调用 camera_->close_camera()，
     * 使后台可能阻塞在 capture_.read() 的 V4L2 select() 立即返回错误，
     * 摄像头由 worker 线程自己关闭，避免跨线程操作 fd 导致 Segmentation fault */
    if (preview_worker_ != nullptr)
    {
        emit request_preview_stop();
        /* 断开 worker -> UI 方向的信号，防止关闭过程中仍有帧回调到主线程 */
        disconnect(preview_worker_, nullptr, this, nullptr);
        /* 断开 UI -> worker 方向的信号，但 request_preview_stop 已经入队不受影响 */
        disconnect(this, nullptr, preview_worker_, nullptr);
    }

    /* 请求线程退出事件循环 */
    if (preview_thread_ != nullptr)
    {
        preview_thread_->quit();
    }

    /* 通过 finished 信号异步清理资源，避免 wait() 阻塞 UI 线程。
     * worker 收到 stop_preview_session 后关闭摄像头，阻塞的 read() 返回错误，
     * grab_preview_frame 发送空帧（已被 disconnect 忽略），事件循环处理 quit 并退出。
     * 整个流程通常在 200ms 内完成（close fd 会使 select 立即返回）。
     * 依赖项：worker 阻塞的 select() 超时由 OPENCV_VIDEOIO_V4L_SELECT_TIMEOUT=2 控制 */
    if (preview_thread_ != nullptr)
    {
        QThread *thread = preview_thread_;
        CameraPreviewWorker *worker = preview_worker_;
        preview_thread_ = nullptr;
        preview_worker_ = nullptr; /* 立即切断成员引用，避免快速切换模式时 lambda 误删新 worker */

        /* 线程退出后在 UI 线程安全释放 worker 和线程对象，
         * worker 按值捕获而非通过 this 访问，确保始终释放正确对象
         *注意下边这个连接函数并未定义槽函数，代表是lambda表达式，无需单独声明定义
        */
        connect(thread, &QThread::finished, this, [worker, thread]()
        {
            if (worker != nullptr)
            {
                delete worker;
            }
            thread->deleteLater(); /* 用 deleteLater 避免父对象 children 列表出现悬空指针 */
        });
    }
}

/**
 * @brief 清除摄像头模式留下的图像与结果状态
 * @param 无
 * @return 无
 */
void MainWindow::reset_camera_state()
{
    image_loaded_ = false;
    has_result_ = false;
    current_image_.release();
    current_gray_.release();
    last_result_ = inspection_result{};
    render_result_text();
}

/**
 * @brief 回退到文件模式的 UI 状态
 * @param 无
 * @return 无
 */
void MainWindow::revert_to_file_mode()
{
    load_image_button_->setEnabled(true);
    toggle_mode_button_->setIcon(QIcon(generate_camera_icon(20)));
    toggle_mode_button_->setText(QString::fromUtf8("Switch to Camera"));
    statusBar()->showMessage(QString::fromUtf8("File mode"));
}

/**
 * @brief 将预览帧刷新到图像显示区
 * @param frame 已归一化为 BGR 三通道的图像
 * @return 无
 */
void MainWindow::update_preview_display(const cv::Mat &frame)
{
    /* 缓存 BGR 原图并生成灰度版本供检测使用 */
    current_image_ = frame.clone();
    /*将当前图转换为灰度图保存在变量current_gray_中*/
    cv::cvtColor(current_image_, current_gray_, cv::COLOR_BGR2GRAY);
    image_loaded_ = true;

    /* 刷新图像显示区，保持宽高比 */
    QImage qimg = mat_to_qimage(current_image_);
    image_label_->setPixmap(
        QPixmap::fromImage(qimg).scaled(
            image_label_->size(),
            Qt::KeepAspectRatio,        /*保持宽高比*/
            Qt::SmoothTransformation)); /*平滑缩放，避免预览图像锯齿 */
}

/**
 * setup_ui - 构建中央控件与布局
 */
void MainWindow::setup_ui()
{
    /* 创建中央 QWidget 和外层垂直布局 */
    QWidget *central = new QWidget(this);
    QVBoxLayout *outer_layout = new QVBoxLayout(central);

    /* 标题标签：在无窗口管理器的嵌入式环境下替代系统标题栏显示窗口名称 */
    QLabel *title_label = new QLabel(QString::fromUtf8("Edge Vision Inspection Terminal"), central);
    title_label->setAlignment(Qt::AlignCenter);    /* 标题文字居中 */
    title_label->setStyleSheet(QString::fromUtf8(
        "font-size: 16px; font-weight: bold;"
        " padding: 4px; background-color: " THEME_TITLE_BAR "; color: " THEME_TEXT ";"));
    outer_layout->addWidget(title_label);

    /* ---- 新增：Tab 标签栏 ---- */
    tab_bar_ = new QTabBar(central);
    tab_bar_->addTab(QString::fromUtf8("Main"));
    tab_bar_->addTab(QString::fromUtf8("Result"));
    tab_bar_->addTab(QString::fromUtf8("Log"));
    /* Tab 栏深色主题样式 */
    tab_bar_->setStyleSheet(QString::fromUtf8(
        "QTabBar::tab {"
        "  background-color: " THEME_TITLE_BAR ";"
        "  color: #888888;"
        "  min-width: 100px;"
        "  min-height: 24px;"
        "  font-size: 14px;"
        "  border: none;"
        "  border-bottom: 2px solid transparent;"
        "  padding: 2px 16px;"
        "}"
        "QTabBar::tab:selected {"
        "  color: " THEME_TEXT ";"
        "  border-bottom: 2px solid " THEME_BUTTON ";"
        "}"
        "QTabBar::tab:hover:!selected {"
        "  color: #bbbbbb;"
        "}"));
    outer_layout->addWidget(tab_bar_);

    /* ---- 新增：页面堆叠容器 ---- */
    stacked_widget_ = new QStackedWidget(central);

    /* 创建 Main 页面容器，将现有内容移入 */
    main_page_ = new QWidget();
    /* 主水平布局：左侧图像区 + 右侧按钮区 */
    QHBoxLayout *main_layout = new QHBoxLayout(main_page_);

    /* 左侧图像区：最小 400x320（适配 1024x600 屏幕布局预算），带边框 */
    image_label_ = new QLabel(main_page_);
    image_label_->setMinimumSize(400, 320);         /* 最小尺寸 400x320，避免挤压状态栏 */
    image_label_->setAlignment(Qt::AlignCenter);    /* 设置图像标签的对齐方式为居中 */
    image_label_->setStyleSheet(QString::fromUtf8(
        "background-color: " THEME_IMAGE_AREA ";"
        " border: 1px solid " THEME_BORDER ";"
        " color: " THEME_TEXT ";"));    /* 深色主题图像区背景 */
    image_label_->setText(QString::fromUtf8("No image loaded"));    /* 初始占位文本 */
    main_layout->addWidget(image_label_, 2);         /* 将图像标签加入主布局，伸缩因子2 */

    /* 右侧按钮 + 结果区 */
    QVBoxLayout *right_layout = new QVBoxLayout();  /* 创建右侧垂直布局 */

    /* 四个功能按钮 */
    load_image_button_ = new QPushButton(QString::fromUtf8("Load Image"), main_page_);
    run_inspection_button_ = new QPushButton(QString::fromUtf8("Run Inspection"), main_page_);
    view_history_button_ = new QPushButton(QString::fromUtf8("View History"), main_page_);
    switch_recipe_button_ = new QPushButton(QString::fromUtf8("Switch Recipe"), main_page_);
    toggle_mode_button_ = new QPushButton(QString::fromUtf8("Switch to Camera"), main_page_);

    /* 应用主题按钮样式 */
    load_image_button_->setStyleSheet(QString::fromUtf8(THEME_BUTTON_STYLE));
    run_inspection_button_->setStyleSheet(QString::fromUtf8(THEME_BUTTON_STYLE));
    view_history_button_->setStyleSheet(QString::fromUtf8(THEME_BUTTON_STYLE));
    switch_recipe_button_->setStyleSheet(QString::fromUtf8(THEME_BUTTON_STYLE));
    toggle_mode_button_->setStyleSheet(QString::fromUtf8(THEME_BUTTON_STYLE));

    /* 设置按钮图标 */
    load_image_button_->setIcon(QIcon(generate_folder_icon(20)));
    load_image_button_->setIconSize(QSize(20, 20));

    toggle_mode_button_->setIcon(QIcon(generate_camera_icon(20)));
    toggle_mode_button_->setIconSize(QSize(20, 20));

    run_inspection_button_->setIcon(QIcon(generate_play_icon(20)));
    run_inspection_button_->setIconSize(QSize(20, 20));

    view_history_button_->setIcon(QIcon(generate_clock_icon(20)));
    view_history_button_->setIconSize(QSize(20, 20));

    switch_recipe_button_->setIcon(QIcon(generate_gear_icon(20)));
    switch_recipe_button_->setIconSize(QSize(20, 20));

    /* OTA 检查更新按钮 */
    check_update_button_ = new QPushButton(QString::fromUtf8("Check Update"), main_page_);
    check_update_button_->setIcon(QIcon(generate_update_icon(20)));
    check_update_button_->setIconSize(QSize(20, 20));
    check_update_button_->setStyleSheet(QString::fromUtf8(THEME_BUTTON_STYLE));

    /* 配方同步按钮 */
    recipe_sync_button_ = new QPushButton(QString::fromUtf8("Upload Download"), main_page_);
    recipe_sync_button_->setIcon(QIcon(generate_sync_icon(20)));
    recipe_sync_button_->setIconSize(QSize(20, 20));
    recipe_sync_button_->setStyleSheet(QString::fromUtf8(THEME_BUTTON_STYLE));

    /* 结果显示区：支持换行、左上对齐、浅灰边框 */
    result_label_ = new QLabel(main_page_);
    result_label_->setWordWrap(true);                       /* 设置结果标签支持换行 */
    result_label_->setAlignment(Qt::AlignTop | Qt::AlignLeft); /* 设置结果标签的对齐方式为左上对齐 */
    result_label_->setText(QString::fromUtf8("Waiting for detection..."));    /* 初始占位文本 */
    result_label_->setStyleSheet(QString::fromUtf8(
        "background-color: " THEME_BG ";"
        " border: 1px solid " THEME_BORDER ";"
        " color: " THEME_TEXT ";"
        " padding: 6px;"));    /* 深色主题结果区 */
    result_label_->setMinimumHeight(200);         /* 设置结果标签的最小高度为 200 */
    result_label_->setTextFormat(Qt::RichText);   /* 显式设置富文本格式，确保 HTML 标签正确渲染 */

    /* 按顺序加入右侧垂直布局 */
    right_layout->addWidget(load_image_button_);
    right_layout->addWidget(toggle_mode_button_);
    right_layout->addWidget(run_inspection_button_);
    right_layout->addWidget(view_history_button_);
    right_layout->addWidget(switch_recipe_button_);
    right_layout->addWidget(check_update_button_);
    right_layout->addWidget(recipe_sync_button_);
    right_layout->addWidget(result_label_, 1);

    /* 将右侧布局加入主水平布局，伸缩因子1 */
    main_layout->addLayout(right_layout, 1);

    /* 将主水平布局加入外层垂直布局（标题标签下方），伸缩因子1使内容区填满剩余空间 */
    stacked_widget_->addWidget(main_page_);   /* page 0: Main */

    /* 创建结果详情页并加入堆叠容器 */
    result_page_ = new ResultPage();
    stacked_widget_->addWidget(result_page_);  /* page 1: Result */

    /* 创建日志页并加入堆叠容器 */
    log_page_ = new LogPage();
    stacked_widget_->addWidget(log_page_);   /* page 2: Log */

    outer_layout->addWidget(stacked_widget_, 1);
    this->setCentralWidget(central); /* 设置为中心区域*/

    /* 硬限制 stacked_widget_ 最大高度，防止图片加载后 sizeHint 膨胀挤压状态栏
     * 450px = 600(屏幕) - 36(工具栏) - 22(状态栏) - 22(布局边距) - 24(标题) - 30(Tab栏) - 18(间距) + 余量 */
    stacked_widget_->setMaximumHeight(450);

    /* 连接 Tab 切换信号 */
    connect(tab_bar_, SIGNAL(currentChanged(int)),
            this, SLOT(on_tab_changed(int)));

    /* 连接信号和槽 */
    connect(load_image_button_, SIGNAL(clicked()),
            this, SLOT(on_load_image_clicked()));       /* 连接加载图片按钮点击信号和槽函数 */
    connect(run_inspection_button_, SIGNAL(clicked()),
            this, SLOT(on_run_inspection_clicked()));     /* 连接执行检测按钮点击信号和槽函数 */
    connect(view_history_button_, SIGNAL(clicked()),
            this, SLOT(on_view_history_clicked()));       /* 连接查看历史按钮点击信号和槽函数 */
    connect(switch_recipe_button_, SIGNAL(clicked()),
            this, SLOT(on_switch_recipe_clicked()));       /* 连接切换配方按钮点击信号和槽函数 */
    /* 连接检查更新按钮信号和槽函数 */
    connect(check_update_button_, SIGNAL(clicked()),
            this, SLOT(on_check_update_clicked()));
    /* 连接配方同步按钮信号和槽函数 */
    connect(recipe_sync_button_, SIGNAL(clicked()),
            this, SLOT(on_recipe_sync_clicked()));
    /* 连接切换模式按钮信号和槽函数 */
    connect(toggle_mode_button_, SIGNAL(clicked()),
            this, SLOT(on_toggle_mode_clicked()));
    /* 创建预览定时器，初始不启动；parent 设为 this，随窗口一起销毁 */
    preview_timer_ = new QTimer(this);
    connect(preview_timer_, SIGNAL(timeout()), this, SLOT(on_preview_tick()));
}

/**
 * setup_menu_bar - 构建工具栏（操作员输入）
 */
void MainWindow::setup_menu_bar()
{
    /* 创建工具栏，作为主窗口的固定组成部分，不会因弹出新窗口而关闭 */
    QToolBar *toolbar = addToolBar(QString::fromUtf8("Operator Toolbar"));
    /* 禁用工具栏的右键菜单和拖拽移动，保持简洁 */
    toolbar->setMovable(false);

    /* 工具栏深色主题样式 */
    toolbar->setStyleSheet(QString::fromUtf8(
        "QToolBar { background-color: " THEME_TITLE_BAR "; border: none; }"
        "QLabel { color: " THEME_TEXT "; }"
        "QLineEdit {"
        "  background-color: " THEME_IMAGE_AREA ";"
        "  color: " THEME_TEXT ";"
        "  border: 1px solid " THEME_BORDER ";"
        "  border-radius: 4px;"
        "  padding: 4px;"
        "}"));

    /* 添加操作员标签 */
    QLabel *operator_label = new QLabel(QString::fromUtf8("Operator: "), this);
    toolbar->addWidget(operator_label);
    

    /* 创建操作员输入框，嵌入工具栏中 */
    operator_edit_ = new QLineEdit(this);
    operator_edit_->setPlaceholderText(QString::fromUtf8("Enter operator name"));
    operator_edit_->setText(QString::fromUtf8("unknown")); /* 设置默认文本为"unknown" */
    operator_edit_->setFixedWidth(120); /* 设置固定宽度为120 */
    toolbar->addWidget(operator_edit_);

    /* 创建虚拟键盘实例并绑定操作员输入框，
     * 键盘通过 MainWindow 事件过滤器在输入框被点击时弹出。
     * parent 为 this，生命周期随 MainWindow 管理 */
    touch_keyboard_ = new TouchKeyboard(operator_edit_, this);

    /* 在操作员输入框上安装事件过滤器，监听鼠标点击以触发键盘弹出 */
    operator_edit_->installEventFilter(this);


    /* ---- 班次下拉框 ---- */
    QLabel *shift_label = new QLabel(QString::fromUtf8("Shift: "), this);
    shift_label->setStyleSheet(QString::fromUtf8("color: " THEME_TEXT "; font-size: 16px;"));
    toolbar->addWidget(shift_label);

    shift_combo_ = new QComboBox(this);
    shift_combo_->addItem(QString::fromUtf8("day"));
    shift_combo_->addItem(QString::fromUtf8("night"));
    shift_combo_->setCurrentIndex(0); /* 默认 day */
    shift_combo_->setStyleSheet(QString::fromUtf8(
        "QComboBox {"
        "  background-color: " THEME_IMAGE_AREA ";"
        "  color: " THEME_TEXT ";"
        "  border: 1px solid " THEME_BORDER ";"
        "  border-radius: 4px;"
        "  padding: 4px;"
        "}"
        "QComboBox::drop-down {"
        "  border: none;"
        "}"
        "QComboBox QAbstractItemView {"
        "  background-color: " THEME_IMAGE_AREA ";"
        "  color: " THEME_TEXT ";"
        "  selection-background-color: " THEME_BUTTON ";"
        "}"));
    toolbar->addWidget(shift_combo_);


    /* ---- 工单号输入框 ---- */
    QLabel *work_order_label = new QLabel(QString::fromUtf8("Work Order: "), this);
    work_order_label->setStyleSheet(QString::fromUtf8("color: " THEME_TEXT "; font-size: 16px;"));
    toolbar->addWidget(work_order_label);

    work_order_edit_ = new QLineEdit(this);
    work_order_edit_->setPlaceholderText(QString::fromUtf8("WO-20260128-001"));
    work_order_edit_->setFixedWidth(120); /* 设置固定宽度为120 */
    work_order_edit_->setStyleSheet(QString::fromUtf8(
        "QLineEdit {"
        "  background-color: " THEME_IMAGE_AREA ";"
        "  color: " THEME_TEXT ";"
        "  border: 1px solid " THEME_BORDER ";"
        "  border-radius: 4px;"
        "  padding: 4px;"
        "}"));
    toolbar->addWidget(work_order_edit_);

    /* 为工单号输入框创建独立的虚拟键盘并安装事件过滤器 */
    work_order_keyboard_ = new TouchKeyboard(work_order_edit_, this);
    work_order_edit_->installEventFilter(this);

    /* 分隔符 */
    toolbar->addSeparator();
    /* 版本号标签：直接从 version.txt 读取，不依赖 DeviceAgent 初始化状态 */
    std::string ver_str = "unknown";
    std::ifstream ver_file(OTA_DEFAULT_VERSION_FILE);
    if (ver_file.is_open())
    {
        std::getline(ver_file, ver_str);/* 读取一行文本，保存在 ver_str */
        while (!ver_str.empty() && (ver_str.back() == '\r' || ver_str.back() == '\n'))
        {
            ver_str.pop_back();/* 删除末尾的换行符 */
        }
        if (ver_str.empty())
        {
            ver_str = "unknown";
        }
    }

    version_label_ = new QLabel(QString::fromUtf8("v")
        + QString::fromStdString(ver_str), this);
    version_label_->setStyleSheet(QString::fromUtf8(
        "color: " THEME_TEXT "; font-size: 16px; padding-left: 8px;"));
    toolbar->addWidget(version_label_);

    /* 健康状态标签 — 添加到工具栏右侧 */
    disk_status_label_ = new QLabel(QString::fromUtf8("Disk: --"), this);
    disk_status_label_->setStyleSheet(
        QString::fromUtf8("color: ") + THEME_TEXT + "; font-size: 16px;");

    /* WiFi 文字标签 */
    QLabel *wifi_text_label = new QLabel(QString::fromUtf8("WiFi:"), this);
    wifi_text_label->setStyleSheet(QString::fromUtf8("color: ") + THEME_TEXT + "; font-size: 16px;");

    wifi_icon_label_ = new QLabel(this);
    wifi_icon_label_->setPixmap(generate_wifi_icon(18, QColor(THEME_TEXT)));

    watchdog_status_label_ = new QLabel(QString::fromUtf8("WD: --"), this);
    watchdog_status_label_->setStyleSheet(
        QString::fromUtf8("color: ") + THEME_TEXT + "; font-size: 16px;");

    /* 分隔符 + 健康状态标签 */
    toolbar->addSeparator();
    toolbar->addWidget(disk_status_label_);
    toolbar->addSeparator();
    toolbar->addWidget(wifi_text_label);
    toolbar->addWidget(wifi_icon_label_);
    toolbar->addSeparator();
    toolbar->addWidget(watchdog_status_label_);

    /*添加分隔符*/
    toolbar->addSeparator();
    /* 实时时钟标签 — 工具栏最右侧 */
    clock_label_ = new QLabel(this);
    clock_label_->setStyleSheet(
        QString::fromUtf8("color: ") + THEME_TEXT + "; font-size: 16px;");
    /* 立即显示当前时间，避免启动时短暂空白 */
    clock_label_->setText(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss"));
    toolbar->addWidget(clock_label_);

    /* 创建时钟刷新定时器，每 1000ms 刷新一次 */
    clock_timer_ = new QTimer(this);
    connect(clock_timer_, SIGNAL(timeout()), this, SLOT(on_clock_tick()));
    clock_timer_->start(1000);
}

/**
 * @brief 事件过滤器：监听操作员输入框的鼠标点击，触发虚拟键盘弹出
 * @param obj 事件来源对象
 * @param event 事件
 * @return 不拦截事件，始终返回 false
 */
bool MainWindow::eventFilter(QObject *obj, QEvent *event)
{
    /* 处理操作员输入框的鼠标点击事件，弹出对应虚拟键盘 */
    if (obj == operator_edit_ && event->type() == QEvent::MouseButtonPress && touch_keyboard_ != nullptr)
    {
        touch_keyboard_->popup();
    }
    /* 处理工单号输入框的鼠标点击事件，弹出对应虚拟键盘 */
    if (obj == work_order_edit_ && event->type() == QEvent::MouseButtonPress && work_order_keyboard_ != nullptr)
    {
        work_order_keyboard_->popup();
    }

    /* 不拦截，让事件继续传递到目标控件 */
    return false;
}

/**
 * @brief 启动检测工作线程并连线
 */
void MainWindow::setup_worker_thread()
{
    /* 工作线程归 MainWindow 所有，但 Worker 对象不能挂父级，否则 moveToThread 会失败 */
    worker_thread_ = new QThread(this);
    worker_ = new InspectionWorker();
    worker_->moveToThread(worker_thread_); /* 将 worker_ 移动到 worker_thread_ 线程，worker_的槽函数将在该线程中执行 */

    /* 线程结束后自动删除 Worker 对象 */
    connect(worker_thread_, SIGNAL(finished()),
            worker_, SLOT(deleteLater()));

    /* 主窗口信号 -> Worker 槽：包含 db_path、recipe、gray、persist_image、operator_name、shift、work_order */
    /*当主窗口点击执行检测时会发送检测信号，worker_(在工作线程中)接收到信号后调用 request_inspection 完成检测+持久化闭环*/
    connect(this, SIGNAL(start_inspection(QString, recipe_config, cv::Mat, cv::Mat, QString, QString, QString)),
            worker_, SLOT(request_inspection(QString, recipe_config, cv::Mat, cv::Mat, QString, QString, QString)));

    /* Worker 信号 -> 主窗口槽：检测完成回传完整执行结果 */
    /*当信号和槽函数带有参数时，在连接函数里边要写明参数的类型，但可以不写参数名称*/
    connect(worker_, SIGNAL(inspection_finished(inspection_execution_result)),
            this, SLOT(on_inspection_finished(inspection_execution_result)));

    /* 启动工作线程 */
    /*调用start方法创建线程worker_thread_,并执行该线程，该线程会调用run方法，
    *run方法中会调用exec()函数，该函数会启动事件循环，即检测到信号时才会唤醒，否则处于阻塞态。
    */
    worker_thread_->start();
}

/**
 * @brief 创建 OTA 工作线程、代理对象并连线信号槽
 * @return 无
 */
void MainWindow::setup_ota_thread()
{
    /* 创建 OTA 工作线程和代理对象，
     * DeviceAgent 不能挂父级，否则 moveToThread 会失败 */
    ota_thread_ = new QThread(this);
    device_agent_ = new DeviceAgent();
    device_agent_->moveToThread(ota_thread_);

    /* 线程结束后自动删除 DeviceAgent */
    connect(ota_thread_, SIGNAL(finished()),
            device_agent_, SLOT(deleteLater()));

    /* DeviceAgent 信号 → MainWindow 槽 */
    connect(device_agent_, SIGNAL(state_changed(int, QString)),
            this, SLOT(on_ota_state_changed(int, QString)));
    connect(device_agent_, SIGNAL(update_available(QString, QString)),
            this, SLOT(on_ota_update_available(QString, QString)));
    connect(device_agent_, SIGNAL(update_finished(bool, QString)),
            this, SLOT(on_ota_update_finished(bool, QString)));
    /* 连接单文件传输完成信号，用于配方同步对话框状态更新 */
    connect(device_agent_, SIGNAL(file_transfer_finished(bool, QString)),
            this, SLOT(on_file_transfer_finished(bool, QString)));
    /* 连接配方文件列表获取信号，用于刷新对话框下拉框 */
    connect(device_agent_, SIGNAL(recipe_file_list_ready(const QStringList &)),
            this, SLOT(on_recipe_file_list_ready(const QStringList &)));

    /* 启动 OTA 线程 */
    ota_thread_->start();

    /* 初始化 OTA 代理（创建暂存目录等） */
    QMetaObject::invokeMethod(device_agent_, "initialize", Qt::QueuedConnection);
}

/**
 * @brief 加载 recipe_path_ 指向的配方 JSON（通过 RecipeService）
 * @return 加载成功返回 true，失败返回 false
 */
bool MainWindow::load_current_recipe()
{
    /* 通过 RecipeService 加载配方，异常已被 service 层捕获 */
    recipe_load_result load_result = recipe_service_.load_recipe(recipe_path_);

    if (!load_result.success)
    {
        /* 加载失败则给出弹窗提示并返回 false */
        recipe_loaded_ = false;                      /* 配方加载失败 */
        QMessageBox::warning(this,
            QString::fromUtf8("Recipe Load Failed"),
            QString::fromStdString(load_result.error_message));
        return false;
    }

    recipe_ = load_result.recipe;                    /* 保存加载成功的配方 */
    recipe_loaded_ = true;                           /* 配方已加载 */
    statusBar()->showMessage(
        QString::fromUtf8("Recipe loaded: ")
        + QString::fromStdString(recipe_.product_code));
    return true;
}

/**
 * on_load_image_clicked - 弹出文件选择对话框并加载图片
 */
void MainWindow::on_load_image_clicked()
{
    /* 弹出选文件对话框，限制常见图片格式，禁用原生对话框避免板端 glibc strcoll_l 崩溃 */
    QString file = QFileDialog::getOpenFileName(this,
        QString::fromUtf8("Select Image for Inspection"),
        QString(),
        QString::fromUtf8("Image Files (*.png *.jpg *.bmp)"),
        nullptr,
        QFileDialog::DontUseNativeDialog);

    /* 用户取消选择则直接返回 */
    if (file.isEmpty())
    {
        return;
    }

    /* 读图，失败则弹警告 */
    cv::Mat bgr = cv::imread(file.toStdString(), cv::IMREAD_COLOR);/*将Qstring类型转换为std string*/
    if (bgr.empty())
    {
        QMessageBox::warning(this,
            QString::fromUtf8("Image Load Failed"),
            QString::fromUtf8("Failed to read the file. Please verify the format."));
        return;
    }

    /* 缓存原图与灰度版本，重置检测结果 */
    current_image_ = bgr;
    cv::cvtColor(bgr, current_gray_, cv::COLOR_BGR2GRAY); /* 将BGR格式转换为灰度图像 */
    image_loaded_ = true;                                /* 图像已加载 */
    has_result_ = false;                                 /* 无检测结果 */
    last_result_ = inspection_result{};                  /* 重置检测结果 */

    /* 刷新图像显示并提示 */
    render_image_with_overlay();
    result_label_->setText(QString::fromUtf8("Image loaded. Click 'Run Inspection' to proceed."));
    statusBar()->showMessage(QString::fromUtf8("Image loaded: ") + file);
}

/**
 * render_image_with_overlay - 根据最新结果在原图上画 NG 红框并刷新 QLabel
 */
void MainWindow::render_image_with_overlay()
{
    /* 没图就不画 */
    if (!image_loaded_)
    {
        return;
    }

    /* 调用共享纯函数绘制标注图 */
    cv::Mat display;
    if (has_result_)
    {
        display = draw_inspection_overlay(current_image_, last_result_, recipe_);
    }
    else
    {
        display = current_image_.clone();
    }

    /* 转 QImage 并按 Label 尺寸等比缩放 */
    QImage image = mat_to_qimage(display);
    QPixmap pixmap = QPixmap::fromImage(image).scaled(
        image_label_->size(),           /* 参数1：目标尺寸 */
        Qt::KeepAspectRatio,            /* 参数2：缩放模式，保持宽高比 */
        Qt::SmoothTransformation);      /* 参数3：缩放质量，平滑转换 */
    image_label_->setPixmap(pixmap);    /* 显示图像 */
}

/**
 * render_result_text - 把检测结果写入结果面板
 */
void MainWindow::render_result_text()
{
    /* 无结果则显示占位文本 */
    if (!has_result_)
    {
        result_label_->setText(QString::fromUtf8("Waiting for detection..."));
        return;
    }

    /* 组装多行结果文本 */
    QString text;
    text += QString::fromUtf8("Product: ")
         + QString::fromStdString(recipe_.product_code) + "\n";
    text += QString::fromUtf8("Version: ")
         + QString::fromStdString(recipe_.recipe_version) + "\n";
    /* OK 用绿色，NG 用红色 */
    if (last_result_.pass)
    {
        text += QString::fromUtf8("Result: <font color='" THEME_PASS "'>OK</font>\n");
    }
    else
    {
        text += QString::fromUtf8("Result: <font color='" THEME_FAIL "'>NG</font>\n");
    }
    text += QString::fromUtf8("OK/NG: ")
         + QString::number(ok_count_) + " / "
         + QString::number(ng_count_) + "\n";

    /* 计算并显示良率：OK / (OK + NG) * 100%，总次数为 0 时显示 -- */
    int total_count = ok_count_ + ng_count_;
    /* 总次数大于 0 时计算百分比并显示 */
    if (total_count > 0)
    {
        double yield_rate = static_cast<double>(ok_count_) / total_count * 100.0;
        text += QString::fromUtf8("Yield Rate: ")
             + QString::number(yield_rate, 'f', 1) + "%\n\n";
    }
    /* 总次数为 0 时显示占位符 */
    else
    {
        text += QString::fromUtf8("Yield Rate: --\n\n");
    }

    /* 每个检测点：OK 绿色，NG 红色 */
    for (std::size_t index = 0; index < last_result_.items.size(); ++index)
    {
        const inspection_item_result &item = last_result_.items[index];
        QString item_color = item.pass ? THEME_PASS : THEME_FAIL;
        text += QString::fromUtf8("<font color='") + item_color + "'>"
             + QString::fromStdString(item.name) + ": "
             + (item.pass ? "OK" : "NG") + "</font>"
             + QString::fromUtf8(" (score=")
             + QString::number(item.score, 'f', 2)
             + ")\n";
    }
    result_label_->setText(text);
}

/**
 * on_run_inspection_clicked - 触发检测：把任务甩给工作线程
 */
void MainWindow::on_run_inspection_clicked()
{
    /* 摄像头模式：停止预览，直接使用当前预览帧，避免再次 grab 导致帧偏差 */
    if (camera_mode_)
    {
        /* 暂停预览定时器，避免检测期间继续取帧 */
        preview_timer_->stop();
        preview_display_enabled_ = false;

        /* 直接使用 on_preview_tick 已同步好的当前帧与灰度图 */
        if (current_image_.empty() || current_gray_.empty())
        {
            QMessageBox::warning(this,
                QString::fromUtf8("Capture Error"),
                QString::fromUtf8("No valid preview frame is available for inspection."));
            /* 直接恢复预览定时器 */
            preview_display_enabled_ = true;
            preview_timer_->start(PREVIEW_TIMER_INTERVAL_MS);
            return;
        }

        image_loaded_ = true;
        has_result_ = false;
    }

    /* 前置校验：必须有图片 */
    if (!image_loaded_)
    {
        QMessageBox::information(this,
            QString::fromUtf8("Notice"),
            QString::fromUtf8("Please load an image first."));
        return;
    }
    /* 前置校验：必须有配方 */
    if (!recipe_loaded_)
    {
        /* 摄像头模式下需恢复预览，避免定时器被停住后一直挂起 */
        if (camera_mode_)
        {
            on_resume_preview_timeout();
        }
        QMessageBox::information(this,
            QString::fromUtf8("Notice"),
            QString::fromUtf8("Recipe not loaded. Use 'Switch Recipe' to select a recipe file."));
        return;
    }

    /* 真正开始新一轮检测前清空旧结果，避免失败时界面残留上一次输出 */
    has_result_ = false;
    last_result_ = inspection_result{};
    render_image_with_overlay();
    render_result_text();

    /* 检测期间禁用按钮防重复点击 */
    run_inspection_button_->setEnabled(false);
    /* 检测期间禁用模式切换，防止检测中途切换导致状态混乱 */
    toggle_mode_button_->setEnabled(false);
    /* 文件模式才禁用加载按钮；摄像头模式下加载按钮本来就是禁用的 */
    if (!camera_mode_)
    {
        load_image_button_->setEnabled(false);
    }
    statusBar()->showMessage(QString::fromUtf8("Inspection in progress..."));

    /* 发送开始检测信号，包含数据库路径、配方、灰度图、持久化图、操作员、班次和工单号。
     * 使用 clone 方法深拷贝图像，避免跨线程时数据竞争风险 */
    emit start_inspection(QString::fromStdString(db_path_),
                          recipe_,
                          current_gray_.clone(),
                          current_image_.clone(),
                          operator_edit_->text(),
                          shift_combo_->currentText(),
                          work_order_edit_->text());
}

/**
 * @brief 工作线程回传检测执行结果后在 UI 线程刷新
 * @param execution 完整的检测执行结果，包含检测输出、图片路径和写库状态
 */
void MainWindow::on_inspection_finished(const inspection_execution_result &execution)
{
    /* 解锁检测按钮和模式切换按钮 */
    run_inspection_button_->setEnabled(true);
    toggle_mode_button_->setEnabled(true);
    /* 文件模式才恢复加载按钮；摄像头模式下延时恢复预览，让用户先看到本次检测结果 */
    if (!camera_mode_)
    {
        load_image_button_->setEnabled(true);
    }
    else
    {
        /* 检测完成后让结果画面停留 RESULT_HOLD_MS 毫秒，再由守卫槽恢复实时预览 */
        QTimer::singleShot(RESULT_HOLD_MS, this, SLOT(on_resume_preview_timeout()));
    }

    /* 失败情况：检测引擎返回非 0 */
    if (execution.code != 0)
    {
        /* 检测失败时仅关闭 IO 物理输出，保留连续 NG 计数避免告警漏报 */
        io_controller_.silence_outputs();

        /* 保持无结果状态，确保界面不会继续显示上一次检测结果 */
        has_result_ = false;
        last_result_ = inspection_result{};
        /*显示图像*/
        render_image_with_overlay();
        /*显示结果文字*/
        render_result_text();

        QMessageBox::warning(this,
            QString::fromUtf8("Inspection Failed"),
            QString::fromStdString(execution.error_message));
        statusBar()->showMessage(QString::fromUtf8("Inspection failed"));
        return;
    }

    /* 缓存结果并更新计数 */
    last_result_ = execution.result;
    has_result_ = true;
    if (execution.result.pass)
    {
        ok_count_++;
    }
    else
    {
        ng_count_++;
    }

    /* 驱动 IO 设备联动（LED/蜂鸣器） */
    if (execution.result.pass)
    {
        io_controller_.on_result_ok();
    }
    else
    {
        io_controller_.on_result_ng();
    }

    /* 刷新图像与文字 */
    render_image_with_overlay();
    render_result_text();

    /* 同步检测结果到 Result 页面 */
    if (result_page_ != nullptr)
    {
        int total_count = ok_count_ + ng_count_;
        double yield = (total_count > 0)
            ? static_cast<double>(ok_count_) / total_count * 100.0
            : -1.0;
        result_page_->update_result(execution.result,
                                    recipe_,
                                    current_image_,
                                    recipe_.product_code,
                                    execution.result.pass,
                                    yield,
                                    ok_count_,
                                    ng_count_);
    }

    /* 检查记录是否成功写入数据库（持久化已由 InspectionService 在工作线程完成） */
    if (!execution.record_saved)
    {
        QMessageBox::warning(this,
            QString::fromUtf8("Database Write Failed"),
            QString::fromUtf8("Inspection record could not be written to the database. Check terminal output for errors."));
        return;
    }

    /* 更新状态栏 */
    statusBar()->showMessage(
        QString::fromUtf8("Inspection complete: ")
        + (execution.result.pass ? "OK" : "NG")
        + QString::fromUtf8(", record saved"));
}

/**
 * @brief 弹出历史记录对话框（通过 HistoryService 查询）
 */
void MainWindow::on_view_history_clicked()
{
    /* 构造并以模态方式显示历史对话框 */
    HistoryDialog dialog(db_path_, this); /* 在栈上创建一个对话框对象 */
    dialog.exec();                      /* 以模态方式显示对话框 */
    /*模态对话框显示的意思是用户必须先关闭对话框才能操作主窗口，
    *而非模态对话框表示用户可以同时操作主窗口和对话框
    */
}

/**
 * on_switch_recipe_clicked - 选新配方 JSON 并重新加载
 */
void MainWindow::on_switch_recipe_clicked()
{
    /* 弹出 JSON 选择对话框，禁用原生对话框避免板端 glibc strcoll_l 崩溃 */
    QString file = QFileDialog::getOpenFileName(this,
        QString::fromUtf8("Select Recipe File"),
        QString(),
        QString::fromUtf8("JSON Files (*.json)"),
        nullptr,
        QFileDialog::DontUseNativeDialog);

    /* 用户取消则直接返回 */
    if (file.isEmpty())
    {
        return;
    }

    /* 切换配方路径并重新加载 */
    recipe_path_ = file.toStdString();  /* 转换为 std::string 类型 */
    load_current_recipe();              /* 加载当前配方 */

    /* 切配方后清零计数与结果 */
    ok_count_ = 0;
    ng_count_ = 0;
    has_result_ = false;
    render_result_text();               /* 更新结果文本 */
}

/**
 * @brief 切换到摄像头模式：打开摄像头设备，启动预览定时器
 *
 * 设备索引通过环境变量 VISION_CAMERA_INDEX 配置（默认 0 对应 /dev/video0），
 * 部署时若摄像头挂载在其他节点（如 /dev/video2），只需设置 export VISION_CAMERA_INDEX=2
 */
void MainWindow::start_camera_mode()
{
    /* 从环境变量读取摄像头设备索引，未设置时默认为 2 */
    int camera_index = 2;
    const char *env_camera = std::getenv("VISION_CAMERA_INDEX");
    if (env_camera != nullptr)
    {
        camera_index = std::atoi(env_camera);/* atoi代表将字符串转换为整数 */
    }

    /* 创建 V4L2CameraProvider，真正的 open 动作交给后台线程执行 */
    camera_provider_ = new V4L2CameraProvider(camera_index);

    /*创建预览工作线程*/
    setup_preview_worker();

    preview_grab_failure_count_ = 0;    /*抓帧失败计数*/
    preview_request_in_flight_ = false; /*后台抓帧请求*/
    preview_display_enabled_ = false;   /*预览显示使能*/

    /* 禁用文件模式下的按钮 */
    load_image_button_->setEnabled(false);
    run_inspection_button_->setEnabled(false);
    toggle_mode_button_->setEnabled(false);

    /*状态栏显示*/
    statusBar()->showMessage(QString::fromUtf8("Opening camera..."));

    /*发送信号启动预览*/
    emit request_preview_start();

    /* 创建分辨率下拉框，作为 image_label_ 的子控件叠加在左上角 */
    if (resolution_combo_ == nullptr)
    {
        resolution_combo_ = new QComboBox(image_label_);
        resolution_combo_->addItem("640x480");/* 下拉框的第一项，索引为0 */
        resolution_combo_->addItem("1280x720");/* 下拉框的第二项，索引为1 */
        resolution_combo_->setFixedWidth(130);

        /* 半透明深色背景，白色文字，与 UI 主题一致 */
        resolution_combo_->setStyleSheet(
            "QComboBox { background-color: rgba(43,43,43,200); color: #ffffff; "
            "border: 1px solid #555555; padding: 4px 8px; border-radius: 4px; }"
            "QComboBox QAbstractItemView { background-color: #2b2b2b; color: #ffffff; "
            "selection-background-color: #0078d4; }"
            "QComboBox::drop-down { border: none; width: 20px; }"
            "QComboBox::down-arrow { image: none; border-left: 5px solid transparent; "
            "border-right: 5px solid transparent; border-top: 6px solid #ffffff; "
            "margin-right: 6px; }");

        /* 先连接信号，再设索引；设索引前 blockSignals 避免触发冗余重开 */
        connect(resolution_combo_, SIGNAL(currentIndexChanged(const QString &)),
                this, SLOT(on_resolution_changed(const QString &)));
        resolution_combo_->blockSignals(true);
        resolution_combo_->setCurrentIndex(0); /* 默认 640x480，blockSignals 阻止信号发射 */
        resolution_combo_->blockSignals(false);

        /* 定位到 image_label_ 左上角，偏移 8px */
        resolution_combo_->move(8, 8);
        resolution_combo_->show();
    }
    else
    {
         /* 每次进入摄像头模式时重置为默认 640x480，blockSignals 防止触发冗余重开 */
        resolution_combo_->blockSignals(true);
        resolution_combo_->setCurrentIndex(0);
        resolution_combo_->blockSignals(false);
        resolution_combo_->show();
    }
}

/**
 * @brief 后台摄像头会话启动完成后在 UI 线程内处理结果
 * @param success true 表示摄像头已成功打开，false 表示打开失败
 * @return 无
 */
void MainWindow::on_preview_session_started(bool success)
{
    toggle_mode_button_->setEnabled(true);
    run_inspection_button_->setEnabled(true);

    /* 后台打开失败时恢复文件模式 */
    if (!success)
    {
        /*关闭后台预览线程*/
        teardown_preview_worker();
        camera_mode_ = false;
        revert_to_file_mode();/*回退文件模式*/
        QMessageBox::warning(this,
            QString::fromUtf8("Camera Error"),
            QString::fromUtf8("Failed to open /dev/video0 with a stable preview format. Please check the USB camera connection or supported pixel formats."));
        resolution_combo_->hide();/* 隐藏分辨率下拉框 */
        return;
    }

    /* 清理文件模式残留状态，准备进入摄像头预览 */
    reset_camera_state();
    preview_grab_failure_count_ = 0;
    preview_request_in_flight_ = false;
    preview_display_enabled_ = true;

    /* 标记进入摄像头模式 */
    camera_mode_ = true;

    /* 禁用“加载图片”按鈕，摄像头模式下由定时器持续供图 */
    load_image_button_->setEnabled(false);
    toggle_mode_button_->setIcon(QIcon(generate_file_icon(20)));
    toggle_mode_button_->setText(QString::fromUtf8("Switch to File"));
    statusBar()->showMessage(QString::fromUtf8("Camera preview active - press 'Run Inspection' to capture"));

    /* 启动预览定时器，约 30fps */
    preview_timer_->start(PREVIEW_TIMER_INTERVAL_MS);
}

/**
 * @brief 停止摄像头模式：关闭 /dev/video0，停止预览定时器
 */
void MainWindow::stop_camera_mode()
{
    /* 先切回文件模式标志，确保任何晚到的后台帧都会被直接忽略 */
    camera_mode_ = false;
    preview_display_enabled_ = false;

    /* 停止预览定时器 */
    preview_timer_->stop();
    preview_grab_failure_count_ = 0;
    preview_request_in_flight_ = false;

    /* 先回收后台预览线程，再关闭 provider，避免 read_frame 与 close_camera 并发 */
    teardown_preview_worker();

    /* 关闭并释放摄像头数据源（worker 正常拥有 camera，camera_provider_ 通常已为 nullptr） */
    if (camera_provider_ != nullptr)
    {
        camera_provider_->close_camera();
        delete camera_provider_;
        camera_provider_ = nullptr;
    }

    /* 清除摄像头留下的图像状态，防止切回文件模式后误用最后一帧 */
    reset_camera_state();

    /* 恢复文件模式 UI */
    revert_to_file_mode();

    /* 隐藏分辨率下拉框 */
    if (resolution_combo_ != nullptr)
    {
        resolution_combo_->hide();
    }

    /* 同步清空图像显示区 */
    image_label_->clear();
    image_label_->setText(QString::fromUtf8("No image loaded"));
}

/**
 * @brief 切换文件/摄像头模式
 */
void MainWindow::on_toggle_mode_clicked()
{
    /* camera_mode_ 由 start_camera_mode / stop_camera_mode 内部维护 */
    if (!camera_mode_)
    {
        /* 从文件模式切换到摄像头模式 */
        start_camera_mode();
    }
    else
    {
        /* 从摄像头模式切换回文件模式 */
        stop_camera_mode();
    }
}

/**
 * @brief 预览定时器触发：派发抓帧请求
 * @param 无
 * @return 无
 */
void MainWindow::on_preview_tick()
{
    /* 上一帧请求尚未返回时直接跳过，避免后台线程请求堆积 */
    if (preview_request_in_flight_)
    {
        LOG_PRINT_WARN("camera","preview request already in flight\n");
        return;
    }

    preview_request_in_flight_ = true;
    emit request_preview_frame();
}

/**
 * @brief 后台取帧完成后在 UI 线程内处理结果
 * @param success true 表示抓帧成功，false 表示失败
 * @param frame 后台线程返回的 BGR 图像
 * @return 无
 */
void MainWindow::on_preview_frame_ready(bool success, const cv::Mat &frame)
{
    preview_request_in_flight_ = false;

    /* 若主窗口已切回文件模式或预览被冻结，则忽略任何晚到的后台帧 */
    if (!camera_mode_ || !preview_display_enabled_)
    {
        LOG_PRINT_INFO("camera","ignoring late preview frame: camera_mode=%d, preview_display_enabled=%d\n",
                       camera_mode_, preview_display_enabled_);
        return;
    }

    /* 抓帧失败时累计计数，超过阈值后自动断开 */
    if (!success || frame.empty())
    {
        ++preview_grab_failure_count_;

        /* 超过最大失败次数后停止预览，回退到文件模式 */
        if (preview_grab_failure_count_ >= PREVIEW_GRAB_FAILURE_MAX)
        {
            LOG_PRINT_ERR("camera","preview grab failed %d times, stopping camera mode\n", preview_grab_failure_count_);
            preview_timer_->stop();
            stop_camera_mode();
            /* 延迟告警，通知用户摄像头已断开，0代表延迟时间为0毫秒，然后执行槽函数 */
            QTimer::singleShot(0, this, SLOT(on_camera_disconnected()));
        }

        return;
    }

    preview_grab_failure_count_ = 0;
    /* 更新预览显示 */
    update_preview_display(frame);

    /* 若定时器由于某种原因已停止，则重新启动 */
    if (!preview_timer_->isActive())
    {
        LOG_PRINT_INFO("camera","restarting preview timer\n");
        preview_timer_->start(PREVIEW_TIMER_INTERVAL_MS);
    }
}

/**
 * @brief 摄像头断开后的延迟告警槽
 */
void MainWindow::on_camera_disconnected()
{
    QMessageBox::warning(this,
        QString::fromUtf8("Camera Disconnected"),
        QString::fromUtf8("Camera was disconnected. Switched to file mode."));
}

/**
 * @brief 结果停留后恢复预览；若期间已切回文件模式则不恢复
 * @param 无
 * @return 无
 */
void MainWindow::on_resume_preview_timeout()
{
    /* 若已切回文件模式则不恢复 */
    if (!camera_mode_ || preview_timer_ == nullptr)
    {
        LOG_PRINT_ERR("camera","cannot resume preview: not in camera mode or timer not initialized\n");
        return;
    }

    preview_display_enabled_ = true;

    /* 若定时器已停止，重新启动 */
    if (!preview_timer_->isActive())
    {
        LOG_PRINT_INFO("camera","resuming preview timer\n");
        preview_timer_->start(PREVIEW_TIMER_INTERVAL_MS);
    }
}

/**
 * @brief 槽函数：检查更新按钮点击
 * @return 无
 */
void MainWindow::on_check_update_clicked()
{
    /* 禁用按钮防止重复点击 */
    check_update_button_->setEnabled(false);
    statusBar()->showMessage(QString::fromUtf8("Checking for updates..."));
    /* 在 OTA 线程中执行版本检查 */
    QMetaObject::invokeMethod(device_agent_, "check_for_update",
                              Qt::QueuedConnection);
}

/**
 * @brief 配方同步按钮点击槽：构建内联 QDialog，通过 lambda 直接执行导入/导出
 * @return 无
 */
void MainWindow::on_recipe_sync_clicked()
{
    /* 获取当前配方文件名（仅文件名，不含路径） */
    QString current_name = QString::fromStdString(recipe_path_);
    /* 截取最后一个 / 之后的文件名 */
    int last_slash = current_name.lastIndexOf('/');
    if (last_slash >= 0)
    {
        /* 去掉路径前缀，只保留文件名，mid函数用于截取字符串的子串*/
        current_name = current_name.mid(last_slash + 1);
    }

    /* 构建内联对话框 */
    QDialog *dlg = new QDialog(this);
    dlg->setWindowTitle("Recipe Sync");
    dlg->setFixedSize(400, 430);
    dlg->setModal(true);/* 模态对话框 */
    dlg->setStyleSheet(
        "QDialog { background-color: #2b2b2b; }"
        "QLabel { color: #ffffff; }"
    );

    QVBoxLayout *layout = new QVBoxLayout(dlg);

    /* 当前配方文件名 */
    QLabel *current_label = new QLabel("Current: " + current_name, dlg);
    current_label->setAlignment(Qt::AlignCenter);
    current_label->setStyleSheet(QString::fromUtf8("color: " THEME_TEXT ";"));
    layout->addWidget(current_label);
    layout->addSpacing(10);

    /* 状态文字标签，存储到成员变量供异步回调更新 */
    recipe_sync_status_label_ = new QLabel("", dlg);
    recipe_sync_status_label_->setAlignment(Qt::AlignCenter);
    recipe_sync_status_label_->setWordWrap(true);

    /* Refresh 按钮：从服务器获取文件列表 */
    QPushButton *refresh_btn = new QPushButton(QString::fromUtf8("Refresh List"), dlg);
    refresh_btn->setStyleSheet(QString::fromUtf8(THEME_DIALOG_BUTTON_STYLE));
    layout->addWidget(refresh_btn);
    connect(refresh_btn, &QPushButton::clicked, this, [this]() {
        /* 显示刷新中状态 */
        if (recipe_sync_status_label_ != nullptr)
        {
            recipe_sync_status_label_->setText("Fetching file list...");
            recipe_sync_status_label_->setStyleSheet("color: #aaaaaa;");
        }
        /* 异步获取服务器端文件列表 */
        QMetaObject::invokeMethod(device_agent_, "do_list_recipe_files",
                                  Qt::QueuedConnection);
    });

    /* 文件选择下拉框 */
    recipe_sync_file_combo_ = new QComboBox(dlg);
    recipe_sync_file_combo_->setStyleSheet(
        "QComboBox { background-color: " THEME_IMAGE_AREA "; color: " THEME_TEXT ";"
        " border: 1px solid " THEME_BORDER "; padding: 4px 8px; border-radius: 4px; }"
        "QComboBox QAbstractItemView { background-color: " THEME_IMAGE_AREA "; color: " THEME_TEXT "; }"
    );
    layout->addWidget(recipe_sync_file_combo_);

    /* Import 按钮 + lambda 异步下载逻辑 */
    QPushButton *import_btn = new QPushButton(QString::fromUtf8("Import from Server"), dlg);
    import_btn->setStyleSheet(QString::fromUtf8(THEME_DIALOG_BUTTON_STYLE));
    layout->addWidget(import_btn);
    connect(import_btn, &QPushButton::clicked, this, [this, dlg]() {
        /* 下拉框未选择文件时提示 */
        if (this->recipe_sync_file_combo_ == nullptr
            || this->recipe_sync_file_combo_->currentText().isEmpty())
        {
            if (recipe_sync_status_label_ != nullptr)
            {
                recipe_sync_status_label_->setText("Please refresh and select a file");
                recipe_sync_status_label_->setStyleSheet("color: #ff4444;");
            }
            return;
        }
        /*currentText函数返回当前下拉框中被选中项的文本内容 */
        QString name = this->recipe_sync_file_combo_->currentText();
        QString local = QString::fromUtf8("/opt/platform/config/") + name;

        /* 检查是否已存在同名文件 */
        bool exists = (access(local.toStdString().c_str(), F_OK) == 0);
        /* 文件已存在则询问是否覆盖 */
        if (exists)
        {
            QMessageBox::StandardButton reply = QMessageBox::question(
                dlg, "File Exists",
                QString("Overwrite existing %1?").arg(name),
                QMessageBox::Yes | QMessageBox::No);
            if (reply != QMessageBox::Yes)
            {
                if (recipe_sync_status_label_ != nullptr)
                {
                    recipe_sync_status_label_->setText("Import cancelled");
                    recipe_sync_status_label_->setStyleSheet("color: #44cc44;");
                }
                return;
            }
        }

        /* 显示传输中状态，等待 OTA 线程回调更新 */
        if (recipe_sync_status_label_ != nullptr)
        {
            recipe_sync_status_label_->setText("Transferring...");
            recipe_sync_status_label_->setStyleSheet("color: #aaaaaa;");
        }

        /* 通过 invokeMethod 将下载操作派发到 OTA 工作线程异步执行 */
        QMetaObject::invokeMethod(device_agent_, "do_download_file",
                                  Qt::QueuedConnection,
                                  Q_ARG(QString, name),
                                  Q_ARG(QString, local));
    });

    /* Export 按钮 + lambda 异步上传逻辑 */
    QPushButton *export_btn = new QPushButton(QString::fromUtf8("Export to Server"), dlg);
    export_btn->setStyleSheet(QString::fromUtf8(THEME_DIALOG_BUTTON_STYLE));
    layout->addWidget(export_btn);
    connect(export_btn, &QPushButton::clicked, this, [this]() {
        /* 提取当前配方文件名 */
        std::string local = recipe_path_;
        /* 提取文件名部分 */
        std::string filename = local.substr(local.find_last_of('/') + 1);

        /* 显示传输中状态，等待 OTA 线程回调更新 */
        if (recipe_sync_status_label_ != nullptr)
        {
            recipe_sync_status_label_->setText("Transferring...");
            recipe_sync_status_label_->setStyleSheet("color: #aaaaaa;");
        }

        /* 通过 invokeMethod 将上传操作派发到 OTA 工作线程异步执行 */
        QMetaObject::invokeMethod(device_agent_, "do_upload_file",
                                  Qt::QueuedConnection,
                                  Q_ARG(QString, QString::fromStdString(local)),
                                  Q_ARG(QString, QString::fromStdString(filename)));
    });

    /* Upload CSV 按钮 + lambda 异步上传逻辑 */
    QPushButton *upload_csv_btn = new QPushButton(QString::fromUtf8("Upload CSV"), dlg);
    upload_csv_btn->setStyleSheet(QString::fromUtf8(THEME_DIALOG_BUTTON_STYLE));
    layout->addWidget(upload_csv_btn);
    connect(upload_csv_btn, &QPushButton::clicked, this, [this, dlg]() {
        /* 弹出文件选择对话框，选择本地 CSV 文件 */
        QString csv_file = QFileDialog::getOpenFileName(
            dlg,
            QString::fromUtf8("Select CSV File"),
            QString::fromUtf8("csv"),
            QString::fromUtf8("CSV Files (*.csv)"),
            nullptr,
            QFileDialog::DontUseNativeDialog);

        /* 用户取消选择时直接返回 */
        if (csv_file.isEmpty())
        {
            return;
        }

        /* 提取文件名 */
        QString filename = csv_file.section('/', -1);

        /* 显示传输中状态 */
        if (recipe_sync_status_label_ != nullptr)
        {
            recipe_sync_status_label_->setText("Uploading CSV...");
            recipe_sync_status_label_->setStyleSheet("color: #aaaaaa;");
        }

        /* 通过 invokeMethod 将上传操作派发到 OTA 工作线程异步执行 */
        QMetaObject::invokeMethod(device_agent_, "do_upload_csv_file",
                                  Qt::QueuedConnection,
                                  Q_ARG(QString, csv_file),
                                  Q_ARG(QString, filename));
    });

    /* Upload Image 按钮 + lambda 异步上传逻辑 */
    QPushButton *upload_img_btn = new QPushButton(QString::fromUtf8("Upload Image"), dlg);
    upload_img_btn->setStyleSheet(QString::fromUtf8(THEME_DIALOG_BUTTON_STYLE));
    layout->addWidget(upload_img_btn);
    connect(upload_img_btn, &QPushButton::clicked, this, [this, dlg]() {
        /* 弹出文件选择对话框，选择本地图片文件 */
        QString image_file = QFileDialog::getOpenFileName(
            dlg,
            QString::fromUtf8("Select Image File"),
            QString::fromUtf8("/opt/platform/images"),
            QString::fromUtf8("Images (*.jpg *.png *.bmp)"),
            nullptr,
            QFileDialog::DontUseNativeDialog);

        /* 用户取消选择时直接返回 */
        if (image_file.isEmpty())
        {
            return;
        }

        /* 提取文件名 */
        QString filename = image_file.section('/', -1);

        /* 显示传输中状态 */
        if (recipe_sync_status_label_ != nullptr)
        {
            recipe_sync_status_label_->setText("Uploading image...");
            recipe_sync_status_label_->setStyleSheet("color: #aaaaaa;");
        }

        /* 通过 invokeMethod 将上传操作派发到 OTA 工作线程异步执行 */
        QMetaObject::invokeMethod(device_agent_, "do_upload_image_file",
                                  Qt::QueuedConnection,
                                  Q_ARG(QString, image_file),
                                  Q_ARG(QString, filename));
    });

    layout->addSpacing(10);
    layout->addWidget(recipe_sync_status_label_);
    layout->addStretch();

    /* Close 按钮 */
    QPushButton *close_btn = new QPushButton(QString::fromUtf8("Close"), dlg);
    close_btn->setStyleSheet(QString::fromUtf8(THEME_DIALOG_BUTTON_STYLE));
    layout->addWidget(close_btn, 0, Qt::AlignRight);
    /* 关闭对话框 */
    connect(close_btn, SIGNAL(clicked()), dlg, SLOT(reject()));

    dlg->exec();/* 显示对话框并等待用户关闭 */
    recipe_sync_status_label_ = nullptr; /* 对话框关闭后清空指针，防止异步回调访问已销毁对象 */
    recipe_sync_file_combo_ = nullptr;   /* 同步清空下拉框指针 */
    dlg->deleteLater();/* 删除对话框对象 */
}

/**
 * @brief 单文件传输完成回调：更新配方同步对话框状态标签
 * @param success true=传输成功，false=传输失败
 * @param message 结果描述
 */
void MainWindow::on_file_transfer_finished(bool success, const QString &message)
{
    /* 对话框未显示时忽略 */
    if (recipe_sync_status_label_ == nullptr)
    {
        return;
    }

    recipe_sync_status_label_->setText(message);
    /* 成功用绿色，失败用红色 */
    if (success)
    {
        recipe_sync_status_label_->setStyleSheet("color: #44cc44;");
    }
    else
    {
        recipe_sync_status_label_->setStyleSheet("color: #ff4444;");
    }
}

/**
 * @brief 配方文件列表获取完成回调：更新下拉框
 * @param files 文件名列表
 */
void MainWindow::on_recipe_file_list_ready(const QStringList &files)
{
    /* 对话框未显示时忽略 */
    if (recipe_sync_file_combo_ == nullptr)
    {
        return;
    }

    recipe_sync_file_combo_->clear();
    recipe_sync_file_combo_->addItems(files);

    if (recipe_sync_status_label_ != nullptr)
    {
        if (files.isEmpty())
        {
            recipe_sync_status_label_->setText("No files found on server");
            recipe_sync_status_label_->setStyleSheet("color: #ff4444;");
        }
        else
        {
            recipe_sync_status_label_->setText(
                QString::number(files.size()) + " file(s) found");
            recipe_sync_status_label_->setStyleSheet("color: #44cc44;");
        }
    }
}

/**
 * @brief 槽函数：OTA 状态变化
 * @param state OTA 状态码
 * @param message 状态消息
 * @return 无
 */
void MainWindow::on_ota_state_changed(int state, const QString &message)
{
    statusBar()->showMessage(message);
    /* 如果进度对话框正在显示，同步更新阶段文字 */
    if (ota_progress_ != nullptr)
    {
        ota_progress_->setLabelText(message);
    }
}

/**
 * @brief 槽函数：发现新版本
 * @param new_version 新版本号
 * @param notes 更新日志
 * @return 无
 */
void MainWindow::on_ota_update_available(const QString &new_version,
                                          const QString &notes)
{
    /* 如果 OTA 进度对话框已存在，说明升级正在进行中，忽略重复触发 */
    if (ota_progress_ != nullptr)
    {
        return;
    }

    /* 恢复按钮 */
    check_update_button_->setEnabled(true);
    /* 弹窗询问用户 */
    QMessageBox::StandardButton reply = QMessageBox::question(
        this,
        QString::fromUtf8("Update Available"),
        QString::fromUtf8("New version %1 available.\n%2\nUpdate now?")
            .arg(new_version).arg(notes),
        QMessageBox::Yes | QMessageBox::No);

    if (reply == QMessageBox::Yes)
    {
        check_update_button_->setEnabled(false);

        /* 创建模态脉冲进度对话框，阻止升级期间误触主界面 */
        ota_progress_ = new QProgressDialog(
            QString::fromUtf8("Downloading update..."),
            QString(),      /* cancelButtonText — setCancelButton(nullptr) 控制可见性 */
            0, 0,           /* range(0,0) = 脉冲模式 */
            this);
        ota_progress_->setWindowTitle(QString::fromUtf8("OTA Update"));
        ota_progress_->setWindowModality(Qt::ApplicationModal);
        ota_progress_->setCancelButton(nullptr);   /* 升级不可中断 */
        ota_progress_->setMinimumSize(400, 120);   /* 适配 1024x600 触摸屏 */
        ota_progress_->setStyleSheet(QString::fromUtf8(
            "QProgressDialog {"
            "  background-color: " THEME_BG ";"
            "  color: " THEME_TEXT ";"
            "  border: 1px solid " THEME_BORDER ";"
            "  border-radius: 6px;"
            "  font-size: 14px;"
            "}"
            "QProgressBar {"
            "  background-color: " THEME_IMAGE_AREA ";"
            "  border: 1px solid " THEME_BORDER ";"
            "  border-radius: 4px;"
            "  text-align: center;"
            "  color: " THEME_TEXT ";"
            "}"
            "QProgressBar::chunk {"
            "  background-color: " THEME_BUTTON ";"
            "  border-radius: 3px;"
            "}"
        ));
        ota_progress_->show();

        /* 在OTA线程中调用 start_update */
        QMetaObject::invokeMethod(device_agent_, "start_update",
                                  Qt::QueuedConnection);
    }
    else
    {
        /* 用户拒绝升级，复位 DeviceAgent 状态为 OTA_IDLE */
        QMetaObject::invokeMethod(device_agent_, "cancel_check",
                                  Qt::QueuedConnection);
    }
}

/**
 * @brief 槽函数：OTA 升级完成
 * @param success 是否成功
 * @param message 状态消息
 * @return 无
 */
void MainWindow::on_ota_update_finished(bool success, const QString &message)
{
    /* 关闭并销毁进度对话框 */
    if (ota_progress_ != nullptr)
    {
        ota_progress_->close();
        ota_progress_->deleteLater();
        ota_progress_ = nullptr;          /* 立即置空，阻止后续 state_changed 更新已关闭的对话框 */
    }

    check_update_button_->setEnabled(true);
    if (success)
    {
        QMessageBox::information(this,
            QString::fromUtf8("Update Complete"),
            QString::fromUtf8("version is same,can not update"));
    }
    else
    {
        QMessageBox::warning(this,
            QString::fromUtf8("Update Failed"),
            message);
        statusBar()->showMessage(QString::fromUtf8("Update failed"));
    }
}

/**
 * @brief 创建健康巡检线程：创建 HealthMonitor 对象、迁移到工作线程、连接信号
 * @return 无
 */
void MainWindow::setup_health_monitor()
{
    /* 创建工作线程 */
    health_thread_ = new QThread(this);

    /* 创建 HealthMonitor 并迁移到工作线程 */
    health_monitor_ = new HealthMonitor();
    health_monitor_->moveToThread(health_thread_);

    /* 连接健康状态信号 */
    connect(health_monitor_, SIGNAL(health_status_changed(QString, int, bool, bool)),
            this, SLOT(on_health_status_changed(QString, int, bool, bool)));

    /* 线程启动后初始化 */
    connect(health_thread_, SIGNAL(started()), health_monitor_, SLOT(initialize()));

    /* 启动线程 */
    health_thread_->start();
}

/**
 * @brief 创建健康处置服务：从配方获取图片保存根目录，连接 HealthMonitor 信号
 * @return 无
 */
void MainWindow::setup_health_service()
{
    /* 从当前已加载配方获取图片保存根目录 */
    std::string image_root_dir = recipe_.image_save.root_dir;

    /* 创建 HealthService 并迁移到健康巡检线程（须与 health_monitor_ 同线程） */
    health_service_ = new HealthService(image_root_dir);
    health_service_->moveToThread(health_thread_);

    /* 连接 HealthMonitor 的健康状态信号到 HealthService 的处置槽 */
    connect(health_monitor_, SIGNAL(health_status_changed(QString, int, bool, bool)),
            health_service_, SLOT(on_disk_status_changed(QString, int)));
}

/**
 * @brief 健康状态变化回调：更新工具栏磁盘/WiFi/看门狗状态指示器
 * @param disk_status 磁盘状态（"OK"/"WARN"/"ERR"/"UNKNOWN"）
 * @param disk_usage_percent 使用率百分比
 * @param network_online 网络是否在线
 * @param watchdog_ok 看门狗是否正常
 * @return 无
 */
void MainWindow::on_health_status_changed(const QString &disk_status,
                                          int disk_usage_percent,
                                          bool network_online,
                                          bool watchdog_ok)
{
    /* 更新磁盘状态文字和颜色 */
    QString disk_color;
    if (disk_status == "ERR")
    {
        disk_color = THEME_FAIL;
    }
    else if (disk_status == "WARN")
    {
        disk_color = THEME_ORANGE; /* 橙色 */
    }
    else
    {
        disk_color = THEME_TEXT;
    }

    QString disk_text = "Disk: " + disk_status;
    if (disk_usage_percent >= 0)
    {
        disk_text += " " + QString::number(disk_usage_percent) + "%";
    }
    disk_status_label_->setText(disk_text);
    disk_status_label_->setStyleSheet(
        QString::fromUtf8("color: ") + disk_color + "; font-size: 16px;");

    /* 更新 WiFi 图标颜色 */
    QColor wifi_color = network_online ? QColor(THEME_PASS) : QColor(THEME_FAIL);
    wifi_icon_label_->setPixmap(generate_wifi_icon(18, wifi_color));

    /* 更新看门狗状态 */
    QString wd_text = watchdog_ok ? "WD: OK" : "WD: ERR";
    QString wd_color = watchdog_ok ?  THEME_TEXT: THEME_FAIL;
    watchdog_status_label_->setText(wd_text);
    watchdog_status_label_->setStyleSheet(
        QString::fromUtf8("color: ") + wd_color + "; font-size: 16px;");

}

/**
 * @brief 时钟定时器每秒触发：刷新工具栏时钟标签为当前系统时间
 * @return 无
 */
void MainWindow::on_clock_tick()
{
    if (clock_label_ == nullptr)
    {
        return;
    }
    clock_label_->setText(
        QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss"));
}

/**
 * @brief 分辨率下拉框切换槽：异步通知 preview_worker 切换分辨率
 * @param resolution_text 分辨率字符串（"640x480" 或 "1280x720"）
 */
void MainWindow::on_resolution_changed(const QString &resolution_text)
{
    /* preview_worker 未就绪时忽略 */
    if (preview_worker_ == nullptr)
    {
        return;
    }

    /* 暂停定时器，防止切换期间取帧请求与 close/open 竞态 */
    if (preview_timer_ != nullptr)
    {
        preview_timer_->stop();
    }

    /* 屏蔽切换窗口期的取帧失败，防止 close→open 间隙的失败计数误触断连告警
     * on_resolution_session_started 成功后会重新置为 true */
    preview_display_enabled_ = false;

    int width = 640;
    int height = 480;

    /* 非默认值 640x480 时为 1280x720 */
    if (resolution_text == "1280x720")
    {
        width = 1280;
        height = 720;
    }

    /* 异步调用 preview_worker 的 set_resolution 槽，避免阻塞 UI */
    QMetaObject::invokeMethod(preview_worker_, "set_resolution",
                              Qt::QueuedConnection,
                              Q_ARG(int, width),
                              Q_ARG(int, height));
}

/**
 * @brief 分辨率切换完成后重置失败计数并恢复预览定时器
 * @param success true=切换成功，false=切换失败
 */
void MainWindow::on_resolution_session_started(bool success)
{
    /* 重置取帧失败计数，避免切换期间的失败累加触发断连 */
    preview_grab_failure_count_ = 0;

    if (!success)
    {
        LOG_PRINT_ERR("camera", "resolution switch failed, camera may be disconnected\n");
        return;
    }

    /* 恢复预览显示 */
    preview_display_enabled_ = true;

    /* 重新启动预览定时器 */
    if (preview_timer_ != nullptr && !preview_timer_->isActive())
    {
        preview_timer_->start(PREVIEW_TIMER_INTERVAL_MS);
    }

    statusBar()->showMessage(QString::fromUtf8("Resolution changed, preview active"));
}

/**
 * @brief Tab 标签切换槽：将 QStackedWidget 切换到对应索引的页面
 * @param index Tab 索引（0=Main, 1=Result, 2=Log）
 * @return 无
 */
void MainWindow::on_tab_changed(int index)
{
    /* 切换 QStackedWidget 到目标页面 */
    if (stacked_widget_ != nullptr)
    {
        stacked_widget_->setCurrentIndex(index);
    }
}

