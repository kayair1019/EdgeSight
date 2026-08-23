/*
 * 结果详情页 Widget 头文件
 *
 * 该文件负责声明 ResultPage 类：
 * 展示最近一次检测的完整详情，包括标注了 NG 红框的图像和各检测项明细表格。
 * 作为 QStackedWidget 的 page 1，由 MainWindow 持有。
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/7/2
 * 项目已申请版权，请勿倒卖！
 */

#ifndef RESULT_PAGE_HPP
#define RESULT_PAGE_HPP

#include <QWidget>                                  /* 基类 */
#include <QLabel>                                   /* 图像和摘要显示 */
#include <QTableWidget>                             /* 检测项明细表格 */
#include <QVBoxLayout>                              /* 垂直布局 */

#include <opencv2/core.hpp>                         /* cv::Mat */

#include "core/result.hpp"                          /* inspection_result */
#include "core/recipe_parse/recipe.hpp"             /* recipe_config */

/**
 * ResultPage - 结果详情页 Widget
 *
 * 展示最近一次检测的标注图像和检测项明细表格。
 * 由 MainWindow 在 on_inspection_finished 中调用 update_result() 更新数据。
 */
class ResultPage : public QWidget
{
    Q_OBJECT

public:
    /**
     * @brief 构造函数，创建布局并显示占位文字
     * @param parent 父窗口指针
     */
    ResultPage(QWidget *parent = nullptr);

    /**
     * @brief 更新结果页内容：摘要、标注图、检测项表格
     * @param result 检测结果（各检测项 name/pass/score/threshold）
     * @param recipe 当前配方（用于获取 checkpoints[i].rule_type 作为 Algorithm 列）
     * @param image 原始 BGR 图像，由本方法内部绘制 NG 红框
     * @param product_code 产品代码
     * @param overall_pass 整体是否通过
     * @param yield_rate 良率百分比（0~100），负数表示无数据
     * @param ok_count OK 计数
     * @param ng_count NG 计数
     * @return 无
     */
    void update_result(const inspection_result &result,
                       const recipe_config &recipe,
                       const cv::Mat &image,
                       const std::string &product_code,
                       bool overall_pass,
                       double yield_rate,
                       int ok_count,
                       int ng_count);

private:
    QLabel *summary_label_;             /* 顶部摘要行（产品/结果/良率） */
    QLabel *image_label_;               /* 标注图像显示区 */
    QTableWidget *detail_table_;        /* 检测项明细表格 */
};

#endif /* RESULT_PAGE_HPP */
