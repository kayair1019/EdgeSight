/*
 * 日志页 Widget 头文件
 *
 * 该文件负责声明 LogPage 类：
 * 读取系统日志文件并按级别着色显示，提供手动刷新和清空显示功能。
 * 作为 QStackedWidget 的 page 2，由 MainWindow 持有。
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/7/2
 * 项目已申请版权，请勿倒卖！
 */

#ifndef LOG_PAGE_HPP
#define LOG_PAGE_HPP

#include <QWidget>                                  /* 基类 */
#include <QPlainTextEdit>                           /* 日志内容显示区 */
#include <QPushButton>                              /* 功能按钮 */

/* 日志文件路径：板端默认为 /opt/platform/test.txt，
 * Ubuntu 开发环境可通过 CMake -DVISION_LOG_FILE_PATH="./test.txt" 覆盖 */
#ifndef VISION_LOG_FILE_PATH
    #define VISION_LOG_FILE_PATH    "/opt/platform/test.txt"
#endif

/* 日志最大加载行数，避免大文件占用过多内存 */
/*注意该值不能设置过大，否则会导致refresh按钮按下卡顿 */
#define VISION_LOG_MAX_LINES    50

/**
 * LogPage - 日志页 Widget
 *
 * 读取 /opt/platform/test.txt 日志文件，按 ERR/WARN/INFO/DEBUG 级别着色显示。
 * 支持手动 Refresh 和 Clear Display。
 */
class LogPage : public QWidget
{
    Q_OBJECT

public:
    /**
     * @brief 构造函数，创建布局和功能按钮
     * @param parent 父窗口指针
     */
    LogPage(QWidget *parent = nullptr);

public slots:
    /**
     * @brief 重新读取日志文件并刷新显示，最多加载最近 VISION_LOG_MAX_LINES 行
     */
    void refresh_log();

    /**
     * @brief 清空显示区内容（不清除磁盘上的日志文件）
     */
    void clear_display();

private:
    QPlainTextEdit *log_text_;          /* 日志内容显示区（只读、等宽字体） */
    QPushButton *refresh_button_;       /* 手动刷新按钮 */
    QPushButton *clear_button_;         /* 清空显示按钮 */
};

#endif /* LOG_PAGE_HPP */
