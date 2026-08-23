/*
 * UI 主题常量与图标绘制工具头文件
 *
 * 该文件集中声明深灰+科技蓝主题的颜色常量和按钮图标绘制函数，
 * 所有 UI 组件引用此文件统一配色，避免颜色值散落在多个文件中。
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/6/16
 * 项目已申请版权，请勿倒卖！
 */

#ifndef UI_THEME_HPP
#define UI_THEME_HPP

#include <QPixmap>  /* QPixmap 图标载体 */
#include <QColor>   /* QColor 颜色封装 */

/* ---- 颜色常量（QSS 字符串） ---- */

/* 主窗口/对话框背景色 */
#define THEME_BG            "#1A1D24"
/* 图像显示区/表格内容区背景色 */
#define THEME_IMAGE_AREA    "#232833"
/* 功能按钮主色 */
#define THEME_BUTTON        "#2D8CFF"
/* 按钮鼠标悬停色 */
#define THEME_BUTTON_HOVER  "#4DA3FF"
/* 按钮按下色 */
#define THEME_BUTTON_PRESS  "#1A6FD1"
/* 按钮禁用色 */
#define THEME_BUTTON_DIS    "#555555"
/* 检测通过标记色 */
#define THEME_PASS          "#00C853"
/* 检测失败标记色 */
#define THEME_FAIL          "#FF5252"
/* 文字颜色 */
#define THEME_TEXT          "#FFFFFF"
/* 标题栏/表头背景色 */
#define THEME_TITLE_BAR     "#1E2128"
/* 边框/分隔线颜色 */
#define THEME_BORDER        "#3A3F4B"
/* 橙色 */
#define THEME_ORANGE        "#FF9800"

/* ---- 按钮通用样式表 ---- */

/* 功能按钮统一 QSS：蓝色背景、白色文字、圆角、hover/pressed/disabled 状态 */
#define THEME_BUTTON_STYLE \
    "QPushButton {" \
    "  background-color: " THEME_BUTTON ";" \
    "  color: " THEME_TEXT ";" \
    "  border: none;" \
    "  border-radius: 6px;" \
    "  min-height: 34px;" \
    "  font-size: 13px;" \
    "  padding-left: 12px;" \
    "  text-align: left;" \
    "}" \
    "QPushButton:hover {" \
    "  background-color: " THEME_BUTTON_HOVER ";" \
    "}" \
    "QPushButton:pressed {" \
    "  background-color: " THEME_BUTTON_PRESS ";" \
    "}" \
    "QPushButton:disabled {" \
    "  background-color: " THEME_BUTTON_DIS ";" \
    "}"


/* 对话框内操作按钮样式：灰色背景，与主界面蓝色按钮区分 */
#define THEME_DIALOG_BUTTON_STYLE \
    "QPushButton {" \
    "  background-color: #444444;" \
    "  color: #ffffff;" \
    "  border: none;" \
    "  border-radius: 6px;" \
    "  min-height: 36px;" \
    "  font-size: 13px;" \
    "  padding-left: 12px;" \
    "  text-align: left;" \
    "}" \
    "QPushButton:hover {" \
    "  background-color: #555555;" \
    "}" \
    "QPushButton:pressed {" \
    "  background-color: #333333;" \
    "}" \
    "QPushButton:disabled {" \
    "  background-color: #555555;" \
    "}"



/* ---- 图标绘制函数声明 ---- */

/**
 * @brief 绘制文件夹图标（用于 Load Image 按钮）
 * @param size 图标边长（px），默认 24
 * @return 白色文件夹图标的 QPixmap
 */
QPixmap generate_folder_icon(int size = 24);

/**
 * @brief 绘制相机图标（用于 Switch to Camera 按钮）
 * @param size 图标边长（px），默认 24
 * @return 白色相机图标的 QPixmap
 */
QPixmap generate_camera_icon(int size = 24);

/**
 * @brief 绘制文件图标（用于 Switch to File 按钮）
 * @param size 图标边长（px），默认 24
 * @return 白色文件图标的 QPixmap
 */
QPixmap generate_file_icon(int size = 24);

/**
 * @brief 绘制播放三角形图标（用于 Run Inspection 按钮）
 * @param size 图标边长（px），默认 24
 * @return 白色播放图标的 QPixmap
 */
QPixmap generate_play_icon(int size = 24);

/**
 * @brief 绘制时钟图标（用于 View History 按钮）
 * @param size 图标边长（px），默认 24
 * @return 白色时钟图标的 QPixmap
 */
QPixmap generate_clock_icon(int size = 24);

/**
 * @brief 绘制齿轮图标（用于 Switch Recipe 按钮）
 * @param size 图标边长（px），默认 24
 * @return 白色齿轮图标的 QPixmap
 */
QPixmap generate_gear_icon(int size = 24);

/**
 * @brief 绘制同步图标（双向弧形箭头，用于 Recipe Sync 按钮）
 * @param size 图标边长（px），默认 24
 * @return 白色同步图标的 QPixmap
 */
QPixmap generate_sync_icon(int size = 24);

/**
 * @brief 绘制下载箭头图标（用于 Check Update 按钮）
 * @param size 图标边长（px），默认 24
 * @return 白色下载箭头图标的 QPixmap
 */
QPixmap generate_update_icon(int size = 24);

/**
 * @brief 绘制 WiFi 信号图标（3 条弧线 + 底部圆点）
 * @param size 图标边长（px），默认 20
 * @param color 图标颜色（在线绿色 / 离线红色）
 * @return 指定颜色 WiFi 图标的 QPixmap
 */
QPixmap generate_wifi_icon(int size = 20, const QColor &color = QColor("#00C853"));

#endif /* UI_THEME_HPP */
