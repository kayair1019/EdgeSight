/*
 * 触摸屏虚拟键盘组件实现文件
 *
 * 该文件实现 TouchKeyboard 类：
 *  - 构建 5 行按键布局（数字行 + QWERTY 两行 + 功能行 + 操作行）
 *  - 用户点击 QLineEdit 时弹出非模态键盘面板
 *  - 按键点击时向目标输入框追加/删除字符
 *  - 支持大小写切换（Shift）
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/6/16
 * 项目已申请版权，请勿倒卖！
 */

#include "ui/touch_keyboard/touch_keyboard.hpp"         /* 本模块接口 */
#include "ui/ui_theme/ui_theme.hpp"                       /* 主题颜色常量 */

/* 所有按键的共用样式：深色主题、字体大小、最小尺寸、触摸友好的圆角 */
static const char *KEY_STYLE =
    "QPushButton {"
    "  font-size: 18px;"
    "  min-width: 48px;"
    "  min-height: 48px;"
    "  border: 1px solid " THEME_BORDER ";"
    "  border-radius: 4px;"
    "  background: " THEME_TITLE_BAR ";"
    "  color: " THEME_TEXT ";"
    "}"
    "QPushButton:pressed {"
    "  background: " THEME_BUTTON ";"
    "}";

/**
 * @brief 构造虚拟键盘面板，设置无边框非模态并定位到屏幕底部
 * @param target 需要键盘输入的 QLineEdit 指针
 * @param parent 父窗口指针
 */
TouchKeyboard::TouchKeyboard(QLineEdit *target, QWidget *parent)
    : QWidget(parent),
      target_edit_(target),
      shift_active_(false),
      shift_button_(nullptr)
{
    /* 无边框 + 非模态，不抢夺焦点，
     * Qt::Tool 使其作为独立顶层窗口，
     * WindowStaysOnTopHint 确保键盘始终绘制在主窗口之上 */
    setWindowFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
    /* 不抢夺焦点，点击键盘按钮时焦点仍在 QLineEdit 上 */
    setFocusPolicy(Qt::NoFocus);

    /* 定位到屏幕底部，不遮挡菜单栏和输入框，适配 1024x600 分辨率 */
    setGeometry(100, 100, 570, 200);

    /* 键盘面板深色背景 */
    setStyleSheet(QString::fromUtf8(
        "QWidget { background-color: " THEME_BG "; }"));

    /* 构建按键布局 */
    build_layout();

    /* 默认隐藏，等待用户点击输入框时再显示 */
    hide();
}

/**
 * @brief 析构函数
 */
TouchKeyboard::~TouchKeyboard()
{
}

/**
 * @brief 构建 5 行按键布局：数字行、QWERTY 上半行、QWERTY 下半行、功能行、操作行
 */
void TouchKeyboard::build_layout()
{
    /* 外层垂直布局，spacing 控制行间距 */
    QVBoxLayout *main_layout = new QVBoxLayout(this);
    main_layout->setSpacing(TOUCH_KEY_SPACING);

    /* ---- 第 1 行：数字 1-9, 0 ---- */
    QHBoxLayout *row1 = new QHBoxLayout();
    row1->setSpacing(TOUCH_KEY_SPACING);
    const char *digits = "1234567890";
    /* 遍历数字字符串，逐个创建数字按键 */
    for (int i = 0; digits[i] != '\0'; ++i)
    {
        create_key(QString(QChar(digits[i])), row1);
    }
    main_layout->addLayout(row1);

    /* ---- 第 2 行：Q W E R T Y U I O P ---- */
    QHBoxLayout *row2 = new QHBoxLayout();
    row2->setSpacing(TOUCH_KEY_SPACING);
    const char *upper = "QWERTYUIOP";
    /* 遍历字母字符串，逐个创建字母按键并标记为字母键 */
    for (int i = 0; upper[i] != '\0'; ++i)
    {
        /* track_as_letter=true，记录到 letter_buttons_ 供大小写切换时更新标签 */
        create_key(QString(QChar(upper[i])), row2, true);
    }
    main_layout->addLayout(row2);

    /* ---- 第 3 行：A S D F G H J K L ---- */
    QHBoxLayout *row3 = new QHBoxLayout();
    row3->setSpacing(TOUCH_KEY_SPACING);
    const char *middle = "ASDFGHJKL";
    /* 遍历字母字符串，逐个创建字母按键并标记为字母键 */
    for (int i = 0; middle[i] != '\0'; ++i)
    {
        create_key(QString(QChar(middle[i])), row3, true);
    }
    main_layout->addLayout(row3);

    /* ---- 第 4 行：Shift / Z X C V B N M / Backspace ---- */
    QHBoxLayout *row4 = new QHBoxLayout();
    row4->setSpacing(TOUCH_KEY_SPACING);

    /* Shift 切换按钮，记录指针以便切换时更新文字 */
    shift_button_ = new QPushButton(QString::fromUtf8("Shift"), this);
    shift_button_->setFocusPolicy(Qt::NoFocus);              /* 不抢夺输入框焦点 */
    shift_button_->setStyleSheet(QString::fromUtf8(KEY_STYLE));
    shift_button_->setFixedSize(TOUCH_KEY_SIZE * 2, TOUCH_KEY_SIZE);
    row4->addWidget(shift_button_);
    connect(shift_button_, SIGNAL(clicked()), this, SLOT(on_shift_toggle()));

    const char *bottom = "ZXCVBNM";
    /* 遍历字母字符串，逐个创建字母按键并标记为字母键 */
    for (int i = 0; bottom[i] != '\0'; ++i)
    {
        create_key(QString(QChar(bottom[i])), row4, true);
    }

    /* 退格按钮 */
    QPushButton *backspace_btn = new QPushButton(QString::fromUtf8("Del"), this);
    backspace_btn->setFocusPolicy(Qt::NoFocus);              /* 不抢夺输入框焦点 */
    backspace_btn->setStyleSheet(QString::fromUtf8(KEY_STYLE));
    backspace_btn->setFixedSize(TOUCH_KEY_SIZE * 2, TOUCH_KEY_SIZE);
    row4->addWidget(backspace_btn);
    connect(backspace_btn, SIGNAL(clicked()), this, SLOT(on_backspace()));

    main_layout->addLayout(row4);

    /* ---- 第 5 行：Clear / Space / OK / Cancel ---- */
    QHBoxLayout *row5 = new QHBoxLayout();
    row5->setSpacing(TOUCH_KEY_SPACING);

    /* 清空按钮 */
    QPushButton *clear_btn = new QPushButton(QString::fromUtf8("Clear"), this);
    clear_btn->setFocusPolicy(Qt::NoFocus);                  /* 不抢夺输入框焦点 */
    clear_btn->setStyleSheet(QString::fromUtf8(KEY_STYLE));
    clear_btn->setFixedSize(TOUCH_KEY_SIZE * 3, TOUCH_KEY_SIZE);
    row5->addWidget(clear_btn);
    connect(clear_btn, SIGNAL(clicked()), this, SLOT(on_clear()));

    /* 空格按钮，使用独立槽函数 on_space 避免与字母键混淆 */
    QPushButton *space_btn = new QPushButton(QString::fromUtf8("Space"), this);
    space_btn->setFocusPolicy(Qt::NoFocus);                  /* 不抢夺输入框焦点 */
    space_btn->setStyleSheet(QString::fromUtf8(KEY_STYLE));
    space_btn->setFixedSize(TOUCH_KEY_SIZE * 3, TOUCH_KEY_SIZE);
    row5->addWidget(space_btn);
    connect(space_btn, SIGNAL(clicked()), this, SLOT(on_space()));

    /* 确认按钮 */
    QPushButton *ok_btn = new QPushButton(QString::fromUtf8("OK"), this);
    ok_btn->setFocusPolicy(Qt::NoFocus);                     /* 不抢夺输入框焦点 */
    ok_btn->setStyleSheet(QString::fromUtf8(KEY_STYLE));
    ok_btn->setFixedSize(TOUCH_KEY_SIZE * 3, TOUCH_KEY_SIZE);
    row5->addWidget(ok_btn);
    connect(ok_btn, SIGNAL(clicked()), this, SLOT(on_confirm()));

    /* 取消按钮 */
    QPushButton *cancel_btn = new QPushButton(QString::fromUtf8("Cancel"), this);
    cancel_btn->setFocusPolicy(Qt::NoFocus);                 /* 不抢夺输入框焦点 */
    cancel_btn->setStyleSheet(QString::fromUtf8(KEY_STYLE));
    cancel_btn->setFixedSize(TOUCH_KEY_SIZE * 2, TOUCH_KEY_SIZE);
    row5->addWidget(cancel_btn);
    connect(cancel_btn, SIGNAL(clicked()), this, SLOT(on_cancel()));

    main_layout->addLayout(row5);
}

/**
 * @brief 创建单个按键，设置样式和尺寸后加入指定行布局
 * @param text 按键显示文字（也是输入的字符）
 * @param row 按键所属行布局
 * @param track_as_letter 为 true 时将按钮加入 letter_buttons_ 列表，供大小写切换时更新标签
 */
void TouchKeyboard::create_key(const QString &text, QHBoxLayout *row, bool track_as_letter)
{
    QPushButton *btn = new QPushButton(text, this);
    btn->setFocusPolicy(Qt::NoFocus);                        /* 不抢夺输入框焦点 */
    btn->setStyleSheet(QString::fromUtf8(KEY_STYLE));
    btn->setFixedSize(TOUCH_KEY_SIZE, TOUCH_KEY_SIZE);
    row->addWidget(btn);
    /* 字母/数字按键统一连接到 on_key_pressed，通过 sender()->text() 获取字符 */
    connect(btn, SIGNAL(clicked()), this, SLOT(on_key_pressed()));

    /* 字母按键需要追踪，以便 Shift 切换时更新标签大小写 */
    if (track_as_letter)
    {
        letter_buttons_.append(btn);
    }
}

/**
 * @brief 显示键盘面板，由 main_window 在输入框被点击时调用
 */
void TouchKeyboard::popup()
{
    if (!isVisible())
    {
        show();
    }
}

/**
 * @brief 隐藏键盘面板
 */
void TouchKeyboard::dismiss()
{
    hide();
}

/**
 * @brief 字母/数字按键被点击时，向目标输入框追加对应字符
 */
void TouchKeyboard::on_key_pressed()
{
    /* 通过 sender() 获取被点击的按钮，读取其文字作为输入字符 */
    QPushButton *btn = qobject_cast<QPushButton *>(sender());
    if (btn == nullptr)
    {
        return;
    }

    QString ch = btn->text();
    /* 大写未激活时转为小写 */
    if (!shift_active_ && ch.length() == 1 && ch[0].isUpper())
    {
        ch = ch.toLower();
    }

    /* 追加字符到目标输入框 */
    target_edit_->insert(ch);
}

/**
 * @brief 退格键被点击时，删除目标输入框光标前的一个字符
 */
void TouchKeyboard::on_backspace()
{
    target_edit_->backspace();
}

/**
 * @brief 清空目标输入框的全部内容
 */
void TouchKeyboard::on_clear()
{
    target_edit_->clear();
}

/**
 * @brief 确认输入，隐藏键盘面板
 */
void TouchKeyboard::on_confirm()
{
    hide();
}

/**
 * @brief 切换大小写状态，更新 Shift 按钮和所有字母按键的标签文字
 */
void TouchKeyboard::on_shift_toggle()
{
    shift_active_ = !shift_active_;

    /* 更新 Shift 按钮文字区分大小写状态 */
    if (shift_active_)
    {
        shift_button_->setText(QString::fromUtf8("SHIFT"));
    }
    else
    {
        shift_button_->setText(QString::fromUtf8("shift"));
    }

    /* 遍历所有字母按键，同步更新标签大小写 */
    for (QPushButton *btn : letter_buttons_)
    {
        QString label = btn->text();
        if (shift_active_)
        {
            btn->setText(label.toUpper());
        }
        else
        {
            btn->setText(label.toLower());
        }
    }
}

/**
 * @brief 空格键被点击时，向目标输入框插入一个空格字符
 */
void TouchKeyboard::on_space()
{
    target_edit_->insert(QString::fromUtf8(" "));
}

/**
 * @brief 取消输入，隐藏键盘面板（不修改输入框内容）
 */
void TouchKeyboard::on_cancel()
{
    hide();
}
