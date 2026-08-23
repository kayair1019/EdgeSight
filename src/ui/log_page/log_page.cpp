/*
 * 日志页 Widget 实现文件
 *
 * 该文件实现 LogPage 类的全部业务逻辑：
 *  - 构造函数创建布局、功能按钮和日志显示区
 *  - refresh_log() 读取日志文件并按级别着色显示
 *  - clear_display() 清空显示区
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/7/2
 * 项目已申请版权，请勿倒卖！
 */

#include "ui/log_page/log_page.hpp"                     /* 本模块接口 */

#include <QFile>                                    /* 文件读取 */
#include <QTextStream>                              /* 文本流读取 */
#include <QTextCharFormat>                          /* 文本着色格式 */
#include <QScrollBar>                               /* 滚动条控制 */
#include <QHBoxLayout>                              /* 水平布局 */
#include <QFont>                                    /* 字体设置 */
#include <QStringList>                              /* 字符串列表 */
#include <QVBoxLayout>                              /* 垂直布局 */

#include "ui/ui_theme/ui_theme.hpp"                          /* 主题颜色常量 */
#include "data/logger_sys/logger.hpp"                       /* LOG_PRINT_ERR */

/**
 * @brief 构造函数，创建布局和功能按钮
 * @param parent 父窗口指针
 */
LogPage::LogPage(QWidget *parent)
    : QWidget(parent),
      log_text_(nullptr),
      refresh_button_(nullptr),
      clear_button_(nullptr)
{
    /* 深色背景，与主窗口主题一致 */
    this->setStyleSheet(QString::fromUtf8(
        "QWidget { background-color: " THEME_BG "; }"));

    QVBoxLayout *layout = new QVBoxLayout(this);

    /* 顶部按钮栏：Refresh + Clear Display */
    QHBoxLayout *button_layout = new QHBoxLayout();
    /*设置刷新按钮和风格*/
    refresh_button_ = new QPushButton(QString::fromUtf8("Refresh"), this);
    refresh_button_->setStyleSheet(QString::fromUtf8(THEME_BUTTON_STYLE));
    /*设置清空按钮*/
    clear_button_ = new QPushButton(QString::fromUtf8("Clear Display"), this);
    clear_button_->setStyleSheet(QString::fromUtf8(THEME_BUTTON_STYLE));
    /*将按钮添加到布局中*/
    button_layout->addWidget(refresh_button_);
    button_layout->addWidget(clear_button_);
    button_layout->addStretch();
    layout->addLayout(button_layout);/*将水平布局添加到垂直布局中*/

    /* 日志内容显示区：只读、等宽字体、深色背景 */
    log_text_ = new QPlainTextEdit(this);
    log_text_->setReadOnly(true);/*设置为只读*/
    log_text_->setFont(QFont(QString::fromUtf8("Monospace"), 10));/*设置等宽字体*/
    log_text_->setStyleSheet(QString::fromUtf8(
        "QPlainTextEdit {"
        "  background-color: " THEME_IMAGE_AREA ";"
        "  color: " THEME_TEXT ";"
        "  border: 1px solid " THEME_BORDER ";"
        "}"));
    log_text_->setPlainText(QString::fromUtf8("Log file not found"));
    layout->addWidget(log_text_, 1);

    /* 连接按钮信号到槽函数 */
    connect(refresh_button_, SIGNAL(clicked()), this, SLOT(refresh_log()));
    connect(clear_button_, SIGNAL(clicked()), this, SLOT(clear_display()));
}

/**
 * @brief 重新读取日志文件并刷新显示，最多加载最近 VISION_LOG_MAX_LINES 行
 */
void LogPage::refresh_log()
{
    /* 用 QFile 打开日志文件 */
    QFile file(QString::fromUtf8(VISION_LOG_FILE_PATH));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        /* 文件不存在或无法打开时记录错误并显示占位文字 */
        LOG_PRINT_ERR("log_page", "cannot open log file: %s\n", VISION_LOG_FILE_PATH);
        log_text_->setPlainText(QString::fromUtf8("Log file not found"));
        return;
    }

    /* 逐行读取到 QStringList */
    QStringList all_lines;
    QTextStream stream(&file);
    while (!stream.atEnd())
    {
        all_lines.append(stream.readLine());/*逐行读取到all_lines中*/
    }
    file.close();

    /* 若行数超过限制，只取最后 VISION_LOG_MAX_LINES 行 */
    if (all_lines.size() > VISION_LOG_MAX_LINES)
    {
        all_lines = all_lines.mid(all_lines.size() - VISION_LOG_MAX_LINES);
    }

    /* 清空显示区，抑制逐次重绘，批量插入后一次性刷新 */
    log_text_->setUpdatesEnabled(false);
    log_text_->clear();
    for (int i = 0; i < all_lines.size(); ++i)
    {
        const QString &line = all_lines[i]; /* 循环条件已保证边界，无需 at() 额外检查 */

        /* 根据日志级别确定文字颜色 */
        QTextCharFormat fmt;
        if (line.contains("[ERR]"))
        {
            /* 错误日志用红色 */
            fmt.setForeground(QColor(THEME_FAIL));
        }
        else if (line.contains("[WARN]"))
        {
            /* 警告日志用橙色 */
            fmt.setForeground(QColor(THEME_ORANGE));
        }
        else if (line.contains("[INFO]"))
        {
            /* 信息日志用白色 */
            fmt.setForeground(QColor(THEME_TEXT));
        }
        else if (line.contains("[DEBUG]"))
        {
            /* 调试日志用灰色 */
            fmt.setForeground(QColor("#888888"));
        }
        else
        {
            /* 无法识别级别时用默认白色 */
            fmt.setForeground(QColor(THEME_TEXT));
        }

        /* 用 QTextCursor 插入着色文本 */
        log_text_->moveCursor(QTextCursor::End);
        log_text_->textCursor().insertText(line + "\n", fmt);
    }

    /* 恢复绘制，批量渲染所有插入的文本 */
    log_text_->setUpdatesEnabled(true);

    /* 滚动到底部，显示最新日志 */
    QScrollBar *sb = log_text_->verticalScrollBar();/* 获取垂直滚动条 */
    sb->setValue(sb->maximum());/* 滚动到底部 */
}

/**
 * @brief 清空显示区内容（不清除磁盘上的日志文件）
 */
void LogPage::clear_display()
{
    log_text_->clear();
}
