/*
 * 历史记录对话框实现文件
 *
 * 该文件负责通过 HistoryService 查询 SQLite 中的检测记录并以表格方式展示，
 * 支持按时间段/产品型号/检测结果筛选，支持导出 CSV。
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/7/4
 * 项目已申请版权，请勿倒卖！
 */

#include "ui/history_inquire/history_dialog.hpp"                /* 本模块接口 */

#include <QVBoxLayout>                          /* 垂直布局 */
#include <QHBoxLayout>                          /* 水平布局 */
#include <QHeaderView>                          /* 表头设置 */
#include <QMessageBox>                          /* 消息弹窗 */
#include <QInputDialog>                         /* 输入对话框 */
#include <QAbstractItemView>                    /* 编辑触发策略 */
#include <QDate>                                /* QDate 日期类 */
#include <QDateTime>                            /* QDateTime 日期时间类 */
#include <QLabel>                               /* 文本标签 */
#include <QFileInfo>                              /* 文件信息检查 */
#include <vector>                               /* std::vector */

#include "ui/ui_theme/ui_theme.hpp"                       /* 主题颜色常量 */

/* 筛选输入控件统一深色样式 */
static const char *FILTER_INPUT_STYLE =
    "QDateEdit, QComboBox {"
    "  background-color: " THEME_IMAGE_AREA ";"
    "  color: " THEME_TEXT ";"
    "  border: 1px solid " THEME_BORDER ";"
    "  border-radius: 4px;"
    "  padding: 4px 8px;"
    "}"
    "QDateEdit::drop-down, QComboBox::drop-down {"
    "  border: none;"
    "  width: 24px;"
    "}"
    "QDateEdit::down-arrow, QComboBox::down-arrow {"
    "  image: none;"
    "  border-left: 4px solid transparent;"
    "  border-right: 4px solid transparent;"
    "  border-top: 6px solid " THEME_TEXT ";"
    "  margin-right: 6px;"
    "}"
    "QComboBox QAbstractItemView {"
    "  background-color: " THEME_IMAGE_AREA ";"
    "  color: " THEME_TEXT ";"
    "  border: 1px solid " THEME_BORDER ";"
    "  selection-background-color: " THEME_BUTTON ";"
    "}";

/**
 * HistoryDialog 构造函数：初始化筛选栏、表格与数据加载
 */
HistoryDialog::HistoryDialog(const std::string &db_path, QWidget *parent)
    : QDialog(parent),
      db_path_(db_path),
      table_(nullptr),
      close_button_(nullptr),
      start_date_(nullptr),
      end_date_(nullptr),
      product_combo_(nullptr),
      result_combo_(nullptr),
      search_button_(nullptr),
      export_button_(nullptr)
{
    /* 设置对话框几何信息，高度 550 为筛选栏预留空间 */
    this->setGeometry(50, 50, 900, 550);

    /* 对话框深色背景 */
    this->setStyleSheet(QString::fromUtf8(
        "QDialog { background-color: " THEME_BG "; }"));

    /* 标题标签 */
    QLabel *title_label = new QLabel(QString::fromUtf8("Inspection History"), this);
    title_label->setAlignment(Qt::AlignCenter);/*标题文字居中 */
    title_label->setStyleSheet(QString::fromUtf8(
        "font-size: 14px; font-weight: bold;"
        " padding: 4px; background-color: " THEME_TITLE_BAR "; color: " THEME_TEXT ";"));

    /* ========== 筛选栏 ========== */
    QHBoxLayout *filter_layout = new QHBoxLayout();
    filter_layout->setSpacing(6);/*筛选栏间距为6*/

    /* 起始日期控件，默认值为今天往前推 2 天 */
    start_date_ = new QDateEdit(QDate::currentDate().addDays(-2), this);
    start_date_->setDisplayFormat(QString::fromUtf8("yyyy-MM-dd"));/*设置日期显示格式为yyyy-MM-dd*/
    start_date_->setFixedWidth(130);/*设置日期控件宽度为130*/
    start_date_->setStyleSheet(QString::fromUtf8(FILTER_INPUT_STYLE));/*设置日期控件样式为FILTER_INPUT_STYLE*/
    start_date_->setCalendarPopup(true);/*设置日历弹出为true*/
    filter_layout->addWidget(start_date_);

    /* 结束日期控件，默认值为今天 */
    end_date_ = new QDateEdit(QDate::currentDate(), this);
    end_date_->setDisplayFormat(QString::fromUtf8("yyyy-MM-dd"));/*设置日期显示格式为yyyy-MM-dd*/
    end_date_->setFixedWidth(130);/*设置日期控件宽度为130*/
    end_date_->setStyleSheet(QString::fromUtf8(FILTER_INPUT_STYLE));/*设置日期控件样式为FILTER_INPUT_STYLE*/
    end_date_->setCalendarPopup(true);/*设置日历弹出为true*/
    filter_layout->addWidget(end_date_);

    /* 产品型号下拉框，从数据库动态填充 */
    product_combo_ = new QComboBox(this);
    product_combo_->setFixedWidth(130);/*设置下拉框宽度为130*/
    product_combo_->setStyleSheet(QString::fromUtf8(FILTER_INPUT_STYLE));/*设置下拉框样式为FILTER_INPUT_STYLE*/
    filter_layout->addWidget(product_combo_);

    /* 检测结果下拉框：All / OK / NG */
    result_combo_ = new QComboBox(this);
    result_combo_->setFixedWidth(130);/*设置下拉框宽度为130*/
    result_combo_->setStyleSheet(QString::fromUtf8(FILTER_INPUT_STYLE));/*设置下拉框样式为FILTER_INPUT_STYLE*/
    result_combo_->addItem(QString::fromUtf8("All"));
    result_combo_->addItem(QString::fromUtf8("OK"));
    result_combo_->addItem(QString::fromUtf8("NG"));
    filter_layout->addWidget(result_combo_);

    /* Search 按钮 */
    search_button_ = new QPushButton(QString::fromUtf8("Search"), this);
    search_button_->setFixedWidth(130);/*设置按钮宽度为130*/
    search_button_->setStyleSheet(QString::fromUtf8(FILTER_INPUT_STYLE));/*设置按钮样式为THEME_DIALOG_BUTTON_STYLE*/
    filter_layout->addWidget(search_button_);

    /* Export CSV 按钮 */
    export_button_ = new QPushButton(QString::fromUtf8("Export CSV"), this);
    export_button_->setFixedWidth(130);/*设置按钮宽度为130*/
    export_button_->setStyleSheet(QString::fromUtf8(FILTER_INPUT_STYLE));/*设置按钮样式为THEME_DIALOG_BUTTON_STYLE*/
    filter_layout->addWidget(export_button_);

    /* ========== 表格控件并设置 9 列表头========== */
    table_ = new QTableWidget(this);
    table_->setColumnCount(9);

    /* 表格深色主题样式 */
    table_->setStyleSheet(QString::fromUtf8(
        "QTableWidget {"
        "  background-color: " THEME_IMAGE_AREA ";"
        "  color: " THEME_TEXT ";"
        "  border: 1px solid " THEME_BORDER ";"
        "  gridline-color: " THEME_BORDER ";"
        "}"
        "QHeaderView::section {"
        "  background-color: " THEME_TITLE_BAR ";"
        "  color: " THEME_TEXT ";"
        "  border: 1px solid " THEME_BORDER ";"
        "  padding: 4px;"
        "}"));

    /* 准备表头文本 */
    /* QStringList是QT中专门用于存储多个字符串的容器，使用
    * <<操作符向容器中追加字符串元素，如第0列为时间 
    */
    QStringList headers;
    headers << QString::fromUtf8("Time")
            << QString::fromUtf8("Product")
            << QString::fromUtf8("Result")
            << QString::fromUtf8("Failure Reason")
            << QString::fromUtf8("Operator")
            << QString::fromUtf8("Recipe Version")
            << QString::fromUtf8("Image Path")
            << QString::fromUtf8("Shift")
            << QString::fromUtf8("Work Order");
    table_->setHorizontalHeaderLabels(headers);/*调用表格控件方法来设置表头文本*/

    /* 最后一列自适应填充剩余宽度 */
    table_->horizontalHeader()->setStretchLastSection(true);
    /* 只读表格，禁止任何编辑 */
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);

    /* ========== 布局组装 ========== */
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->addWidget(title_label);
    layout->addLayout(filter_layout);
    layout->addWidget(table_);

    /* Close 按钮，右对齐，保持蓝色主题 */
    close_button_ = new QPushButton(QString::fromUtf8("Close"), this);
    close_button_->setMinimumWidth(120);
    close_button_->setMinimumHeight(40);
    close_button_->setStyleSheet(QString::fromUtf8(THEME_BUTTON_STYLE));
    QHBoxLayout *button_layout = new QHBoxLayout();
    button_layout->addStretch();
    button_layout->addWidget(close_button_);
    layout->addLayout(button_layout);

    /* ========== 信号与槽连接 ========== */
    connect(close_button_, SIGNAL(clicked()), this, SLOT(reject()));
    connect(search_button_, SIGNAL(clicked()), this, SLOT(on_search_clicked()));
    connect(export_button_, SIGNAL(clicked()), this, SLOT(on_export_clicked()));

    /* 连接表格行点击信号到图片查看槽函数 */
    connect(table_, SIGNAL(cellClicked(int,int)), this, SLOT(on_row_clicked(int,int)));

    /* 填充产品型号下拉框 */
    populate_product_combo();

    /* 默认执行一次查询 */
    load_records();
}

/**
 * HistoryDialog 析构函数：Qt 父子机制负责释放子控件
 */
HistoryDialog::~HistoryDialog()
{
}

/**
 * @brief 填充 Product 下拉框的产品型号选项
 */
void HistoryDialog::populate_product_combo()
{
    /* 通过应用层获取产品型号列表（首项为 "All"） */
    std::vector<std::string> codes = history_service_.get_product_codes(db_path_);

    /* 清空并填充下拉框 */
    product_combo_->clear();
    for (std::size_t index = 0; index < codes.size(); ++index)
    {
        product_combo_->addItem(QString::fromStdString(codes[index]));
    }
}

/**
 * @brief Search 按钮点击槽函数：根据筛选条件查询并刷新表格
 */
void HistoryDialog::on_search_clicked()
{
    /* 日期校验：Start 不得晚于 End */
    if (start_date_->date() > end_date_->date())
    {
        QMessageBox::warning(this,
            QString::fromUtf8("Invalid Date Range"),
            QString::fromUtf8("<font color='#FFFFFF'>Start date must not be later than end date.</font>"));
        return;
    }

    load_records();
}

/**
 * @brief Export CSV 按钮点击槽函数：将当前查询结果导出为 CSV
 */
void HistoryDialog::on_export_clicked()
{
    /* 检查是否有数据可导出 */
    if (last_records_.empty())
    {
        QMessageBox::warning(this,
            QString::fromUtf8("Export Failed"),
            QString::fromUtf8("No data to export."));
        return;
    }

    /* 生成默认文件名：export_YYYYMMDD_HHMMSS.csv */
    QString default_name = QDateTime::currentDateTime().toString(
        QString::fromUtf8("'export_'yyyyMMdd_HHmmss'.csv'"));

    /* 弹出输入对话框获取文件名 */
    bool ok = false;
    QString file_name = QInputDialog::getText(this,
        QString::fromUtf8("Export CSV"),
        QString::fromUtf8("<font color='#FFFFFF'>File name:</font>"),
        QLineEdit::Normal,
        default_name,
        &ok);

    /* 用户取消或输入为空时直接返回 */
    if (!ok || file_name.isEmpty())
    {
        return;
    }

    /* 通过应用层导出 */
    service_status status = history_service_.export_records(
        file_name.toStdString(), last_records_);

    if (status.success)
    {
        /* 提示完整导出路径 */
        QString full_path = QString::fromUtf8("csv/") + file_name;
        QMessageBox::information(this,
            QString::fromUtf8("Export Success"),
            QString::fromUtf8("<font color='#FFFFFF'>Exported to %1</font>").arg(full_path));/*设置显示字体为白色 */
    }
    else
    {
        QMessageBox::warning(this,
            QString::fromUtf8("<font color='#FFFFFF'>Export Failed</font>"),
            QString::fromStdString(status.error_message));
    }
}

/**
 * @brief 根据筛选控件构造查询条件并加载记录到表格
 */
void HistoryDialog::load_records()
{
    record_query_condition condition{};
    history_query_result query_result{};

    /* 始终附加 limit = 50，防止大数据量卡顿 */
    condition.limit = 50;

    /* 日期条件：始终启用，Start 拼 " 00:00:00"，End 拼 " 23:59:59" */
    condition.filter_by_start_time = true;
    condition.start_time = start_date_->date().toString(
        QString::fromUtf8("yyyy-MM-dd")).toStdString() + " 00:00:00";

    condition.filter_by_end_time = true;
    condition.end_time = end_date_->date().toString(
        QString::fromUtf8("yyyy-MM-dd")).toStdString() + " 23:59:59";

    /* 产品型号条件：选 "All" 时不过滤 */
    QString product_text = product_combo_->currentText();
    if (product_text != QString::fromUtf8("All"))
    {
        condition.filter_by_product_code = true;
        condition.product_code = product_text.toStdString();
    }

    /* 检测结果条件：选 "All" 时不过滤 */
    QString result_text = result_combo_->currentText();
    if (result_text == QString::fromUtf8("OK"))
    {
        condition.filter_by_pass = true;
        condition.pass_value = true;
    }
    else if (result_text == QString::fromUtf8("NG"))
    {
        condition.filter_by_pass = true;
        condition.pass_value = false;
    }

    /* 通过 HistoryService 执行查询 */
    query_result = history_service_.query_history(db_path_, condition);
    if (!query_result.success)
    {
        QMessageBox::warning(this,
            QString::fromUtf8("Query Failed"),
            QString::fromStdString(query_result.error_message));
        /* 查询失败时清空表格和缓存 */
        last_records_.clear();
        table_->setRowCount(0);
        return;
    }

    /* 缓存查询结果供导出使用 */
    last_records_ = query_result.records;

    /* 按查询结果条数设置行数 */
    table_->setRowCount(static_cast<int>(query_result.records.size()));

    /* 遍历每条记录填入对应单元格 */
    for (std::size_t index = 0; index < query_result.records.size(); ++index)
    {
        const inspection_record &r = query_result.records[index];
        int row = static_cast<int>(index);

        /* 0:时间 1:产品 2:结果 3:失败原因 4:操作员 5:配方版本 6:图片路径 7:班次 8:工单号 */
        /* 填充表格单元格 */
        table_->setItem(row, 0, new QTableWidgetItem(QString::fromStdString(r.inspected_at)));
        table_->setItem(row, 1, new QTableWidgetItem(QString::fromStdString(r.product_code)));

        /* 结果列：OK 绿色，NG 红色 */
        QTableWidgetItem *result_item = new QTableWidgetItem(r.pass ? "OK" : "NG");
        if (r.pass)
        {
            result_item->setForeground(QColor(THEME_PASS));
        }
        else
        {
            result_item->setForeground(QColor(THEME_FAIL));
        }
        table_->setItem(row, 2, result_item);
        table_->setItem(row, 3, new QTableWidgetItem(QString::fromStdString(r.failure_reason)));
        table_->setItem(row, 4, new QTableWidgetItem(QString::fromStdString(r.operator_name)));
        table_->setItem(row, 5, new QTableWidgetItem(QString::fromStdString(r.recipe_version)));
        table_->setItem(row, 6, new QTableWidgetItem(QString::fromStdString(r.image_path)));
        table_->setItem(row, 7, new QTableWidgetItem(QString::fromStdString(r.shift)));
        table_->setItem(row, 8, new QTableWidgetItem(QString::fromStdString(r.work_order)));
    }
}

/**
 * @brief 表格行点击槽函数：弹出图片查看对话框
 * @param row 被点击的行索引
 * @param column 被点击的列索引（未使用）
 */
void HistoryDialog::on_row_clicked(int row, int column)
{
    (void)column; /* 未使用列索引 */

    /* 边界检查：防止越界访问 last_records_ */
    if (row < 0 || row >= static_cast<int>(last_records_.size()))
    {
        return;
    }

    /* 获取图片路径 */
    const std::string &image_path = last_records_[row].image_path;
    QString path = QString::fromStdString(image_path);

    /* 文件存在性检查：路径为空或文件不存在时提示 */
    if (path.isEmpty() || !QFileInfo::exists(path))
    {
        QMessageBox::warning(this,
            QString::fromUtf8("Image Not Found"),
            QString::fromUtf8("<font color='#FFFFFF'>Image file not found or path is empty.</font>"));
        return;
    }

    /* 加载图片 */
    QPixmap pixmap(path);
    if (pixmap.isNull())
    {
        QMessageBox::warning(this,
            QString::fromUtf8("Load Failed"),
            QString::fromUtf8("Cannot load image file."));
        return;
    }

    /* 构建图片查看对话框 */
    QDialog *dlg = new QDialog(this);
    dlg->setWindowTitle(QString::fromUtf8("Image Viewer"));
    dlg->setStyleSheet(QString::fromUtf8(
        "QDialog { background-color: " THEME_BG "; }"
        "QLabel { color: " THEME_TEXT "; }"));

    /* 居中定位：相对于父窗口 HistoryDialog 居中 */
    QRect parent_geo = this->geometry();/*获取父窗口也就是历史记录对话框的坐标*/
    int dlg_w = 640;                    /*设置对话框宽度*/
    int dlg_h = 500;                    /*设置对话框高度*/
    int dlg_x = parent_geo.x() + (parent_geo.width() - dlg_w) / 2; /*计算对话框左上角x坐标*/
    int dlg_y = parent_geo.y() + (parent_geo.height() - dlg_h) / 2; /*计算对话框左上角y坐标*/
    dlg->setGeometry(dlg_x, dlg_y, dlg_w, dlg_h);/*设置对话框位置和大小*/

    QVBoxLayout *layout = new QVBoxLayout(dlg);

    /* 标题标签：仅显示文件名，完整路径放 tooltip */
    QFileInfo file_info(path);
    QLabel *title = new QLabel(file_info.fileName(), dlg);
    title->setAlignment(Qt::AlignCenter);
    title->setToolTip(path);
    title->setStyleSheet(QString::fromUtf8(
        "font-size: 13px; font-weight: bold;"
        " padding: 4px; background-color: " THEME_TITLE_BAR "; color: " THEME_TEXT ";"));
    layout->addWidget(title);

    /* 图片标签：缩放适配对话框大小 */
    QLabel *image_label = new QLabel(dlg);
    image_label->setAlignment(Qt::AlignCenter);
    QPixmap scaled = pixmap.scaled(
        QSize(dlg_w - 40, dlg_h - 120),
        Qt::KeepAspectRatio,
        Qt::SmoothTransformation);
    image_label->setPixmap(scaled);
    layout->addWidget(image_label, 1);

    /* Close 按钮：右对齐，灰色对话框样式 */
    QPushButton *close_btn = new QPushButton(QString::fromUtf8("Close"), dlg);
    close_btn->setMinimumWidth(120);
    close_btn->setMinimumHeight(40);
    close_btn->setStyleSheet(QString::fromUtf8(THEME_BUTTON_STYLE));
    QHBoxLayout *btn_layout = new QHBoxLayout();
    btn_layout->addStretch();
    btn_layout->addWidget(close_btn);
    layout->addLayout(btn_layout);

    /* 连接关闭按钮 */
    connect(close_btn, SIGNAL(clicked()), dlg, SLOT(reject()));

    dlg->exec();
    dlg->deleteLater();
}
