/*
 * 触摸屏虚拟键盘组件头文件
 *
 * 该文件声明 TouchKeyboard 类：
 * 一个面向嵌入式触摸屏的简易虚拟键盘面板，
 * 当用户点击目标 QLineEdit 时弹出，
 * 提供字母、数字和基础编辑功能（退格/清空/大小写切换）。
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/6/16
 * 项目已申请版权，请勿倒卖！
 */

#ifndef TOUCH_KEYBOARD_HPP
#define TOUCH_KEYBOARD_HPP

#include <QWidget>                              /* 非模态面板基类 */
#include <QLineEdit>                            /* 目标文本输入框 */
#include <QPushButton>                          /* 键盘按键 */
#include <QVBoxLayout>                          /* 垂直布局 */
#include <QHBoxLayout>                          /* 水平布局 */
#include <QList>                                /* 字母按键指针列表 */

/* 单个按键的宽高 (px)，适配 1024x600 触摸屏 */
#define TOUCH_KEY_SIZE          48
/* 按键之间的间距 (px) */
#define TOUCH_KEY_SPACING       4

/**
 * TouchKeyboard - 嵌入式触摸屏简易虚拟键盘
 *
 * 以非模态无边框面板形式弹出，不抢夺焦点，
 * 仅在用户点击 QLineEdit 时显示，点击按键时向目标输入框追加或删除字符。
 */
class TouchKeyboard : public QWidget
{
    Q_OBJECT

public:
    /**
     * @brief 构造虚拟键盘并绑定目标输入框
     * @param target 需要键盘输入的 QLineEdit 指针，不能为 nullptr
     * @param parent 父窗口指针，默认为 nullptr
     */
    TouchKeyboard(QLineEdit *target, QWidget *parent = nullptr);

    ~TouchKeyboard();                           /* 析构函数 */

    /**
     * @brief 显示键盘面板，由外部在输入框被点击时调用
     */
    void popup();

    /**
     * @brief 隐藏键盘面板
     */
    void dismiss();

private slots:
    /* 字母/数字按键被点击 */
    void on_key_pressed();
    /* 空格键被点击 */
    void on_space();
    /* 退格键被点击 */
    void on_backspace();
    /* 清空输入框内容 */
    void on_clear();
    /* 确认输入并隐藏键盘 */
    void on_confirm();
    /* 切换大小写 */
    void on_shift_toggle();
    /* 取消输入并隐藏键盘 */
    void on_cancel();

private:
    /* 构建按键布局 */
    void build_layout();
    /* 创建单个按键并加入行布局 */
    void create_key(const QString &text, QHBoxLayout *row, bool track_as_letter = false);

    QLineEdit *target_edit_;                    /* 绑定的目标输入框 */
    bool shift_active_;                         /* 当前是否处于大写状态 */
    QPushButton *shift_button_;                 /* Shift 按钮指针，切换时更新文字 */
    QList<QPushButton *> letter_buttons_;       /* 所有字母按键指针，切换大小写时更新标签 */
};

#endif /* TOUCH_KEYBOARD_HPP */
