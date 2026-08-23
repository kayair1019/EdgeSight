/*
 * 结果详情页 Widget 实现文件
 *
 * 该文件实现 ResultPage 类的全部业务逻辑：
 *  - 构造函数创建布局并显示占位文字
 *  - update_result() 刷新摘要、标注图、检测项明细表格
 * 标注图绘制复用 image_convert 中的 draw_inspection_overlay() 纯函数。
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/7/2
 * 项目已申请版权，请勿倒卖！
 */

#include "ui/result_page/result_page.hpp"                 /* 本模块接口 */

#include <opencv2/imgproc.hpp>                  /* cv::rectangle */

#include "ui/image_trans/image_convert.hpp"                 /* mat_to_qimage + draw_inspection_overlay */
#include "ui/ui_theme/ui_theme.hpp"                          /* 主题颜色常量 */

#include <QHeaderView>                              /* 表格头部设置 */
#include <QPixmap>                                /* 像素图 */

/**
 * @brief 构造函数，创建布局并显示占位文字
 * @param parent 父窗口指针
 */
ResultPage::ResultPage(QWidget *parent)
    : QWidget(parent),
      summary_label_(nullptr),
      image_label_(nullptr),
      detail_table_(nullptr)
{
    /* 深色背景，与主窗口主题一致 */
    this->setStyleSheet(QString::fromUtf8(
        "QWidget { background-color: " THEME_BG "; }"));

    QVBoxLayout *layout = new QVBoxLayout(this);

    /* 顶部摘要行 */
    summary_label_ = new QLabel(QString::fromUtf8("No inspection result yet"), this);
    summary_label_->setStyleSheet(QString::fromUtf8(
        "color: " THEME_TEXT "; font-size: 14px; font-weight: bold; padding: 4px;"));
    layout->addWidget(summary_label_);

    /* 标注图像显示区 */
    image_label_ = new QLabel(this);
    image_label_->setMinimumSize(300, 200);
    image_label_->setAlignment(Qt::AlignCenter);/*中心对齐*/
    image_label_->setStyleSheet(QString::fromUtf8(
        "background-color: " THEME_IMAGE_AREA ";"
        " border: 1px solid " THEME_BORDER ";"
        " color: " THEME_TEXT ";"));
    layout->addWidget(image_label_, 1);

    /* 检测项明细表格：5 列 */
    detail_table_ = new QTableWidget(this);
    detail_table_->setColumnCount(5);
    /* 设置表头标签：检测点名称、算法类型、得分、阈值、通过状态 */
    detail_table_->setHorizontalHeaderLabels(
        QStringList() << "Name" << "Algorithm" << "Score" << "Threshold" << "Pass");
    /* 最后一列（Pass）自动拉伸填满剩余宽度，避免右侧空白 */
    detail_table_->horizontalHeader()->setStretchLastSection(true);
    /* 禁止用户双击编辑表格单元格，仅用于只读展示 */
    detail_table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    /* 设置 Name 和 Algorithm 列宽，防止内容显示过窄 */
    detail_table_->setColumnWidth(0, 200);
    detail_table_->setColumnWidth(1, 200);
    detail_table_->setStyleSheet(QString::fromUtf8(
        "QTableWidget { background-color: " THEME_IMAGE_AREA ";"
        " color: " THEME_TEXT ";"
        " border: 1px solid " THEME_BORDER ";"
        " gridline-color: " THEME_BORDER "; }"
        "QHeaderView::section { background-color: " THEME_TITLE_BAR ";"
        " color: " THEME_TEXT ";"
        " border: 1px solid " THEME_BORDER ";"
        " padding: 4px; }"));
    layout->addWidget(detail_table_);
}

/**
 * @brief 更新结果页内容：摘要、标注图、检测项表格
 * @param result 检测结果（各检测项 name/pass/score/threshold）
 * @param recipe 当前配方（用于获取 checkpoints[i].rule_type 作为 Algorithm 列）
 * @param image 原始 BGR 图像，由本方法内部调用共享纯函数绘制 NG 红框
 * @param product_code 产品代码
 * @param overall_pass 整体是否通过
 * @param yield_rate 良率百分比（0~100），负数表示无数据
 * @param ok_count OK 计数
 * @param ng_count NG 计数
 * @return 无
 */
void ResultPage::update_result(const inspection_result &result,
                               const recipe_config &recipe,
                               const cv::Mat &image,
                               const std::string &product_code,
                               bool overall_pass,
                               double yield_rate,
                               int ok_count,
                               int ng_count)
{
    /* 摘要行：产品 | 结果 | 计数 | 良率 */
    QString summary = QString::fromUtf8("Product: ")
        + QString::fromStdString(product_code)
        + QString::fromUtf8(" | Result: ");
    /*如果通过*/    
    if (overall_pass)
    {
        summary += QString::fromUtf8("<font color='") + THEME_PASS + "'>OK</font>";
    }
    else
    {
        summary += QString::fromUtf8("<font color='") + THEME_FAIL + "'>NG</font>";
    }

    /* OK/NG 计数 */
    summary += QString::fromUtf8(" | OK/NG: ")
        + QString::number(ok_count) + "/" + QString::number(ng_count);
    
    /* 良率百分比 */
    if (yield_rate >= 0)
    {
        summary += QString::fromUtf8(" | Yield: ")
            + QString::number(yield_rate, 'f', 1) + "%";
    }
    summary_label_->setText(summary);/* 设置摘要文字 */
    summary_label_->setTextFormat(Qt::RichText);/* 设置摘要文字格式为富文本 */

    /* 绘制标注图并显示 */
    if (!image.empty())
    {
        const cv::Mat annotated = draw_inspection_overlay(image, result, recipe);
        QImage qimg = mat_to_qimage(annotated);
        image_label_->setPixmap(
            QPixmap::fromImage(qimg).scaled(
                image_label_->size(),
                Qt::KeepAspectRatio,
                Qt::SmoothTransformation));
    }

    /* 填充检测项明细表格 */
    int row_count = static_cast<int>(result.items.size());/*强制转换int类型*/
    detail_table_->setRowCount(row_count);/*设置行数*/
    for (int row = 0; row < row_count; ++row)
    {
        const inspection_item_result &item = result.items[row];

        /* Name 列 */
        detail_table_->setItem(row, 0,
            new QTableWidgetItem(QString::fromStdString(item.name)));/*设置名称*/

        /* Algorithm 列：从配方的 checkpoints 获取 rule_type，防止索引越界 */
        if (row < static_cast<int>(recipe.checkpoints.size()))/*防止索引越界*/
        {
            detail_table_->setItem(row, 1,
                new QTableWidgetItem(
                    QString::fromStdString(recipe.checkpoints[row].rule_type)));/*设置算法类型*/
        }
        else
        {
            detail_table_->setItem(row, 1,
                new QTableWidgetItem(QString::fromUtf8("--")));/*设置--*/
        }

        /* Score 列 */
        detail_table_->setItem(row, 2,
            new QTableWidgetItem(QString::number(item.score, 'f', 2)));/*设置得分*/

        /* Threshold 列 */
        detail_table_->setItem(row, 3,
            new QTableWidgetItem(QString::number(item.threshold, 'f', 2)));/*设置阈值*/

        /* Pass 列：OK 绿色，NG 红色 */
        QString pass_text = item.pass ? "OK" : "NG";
        QTableWidgetItem *pass_item = new QTableWidgetItem(pass_text);
        pass_item->setForeground(
            QColor(item.pass ? THEME_PASS : THEME_FAIL));
        detail_table_->setItem(row, 4, pass_item);
    }
}
