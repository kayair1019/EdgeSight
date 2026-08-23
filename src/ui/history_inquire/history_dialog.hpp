/*
 * 历史记录对话框头文件
 *
 * 该文件负责声明历史记录对话框：
 * 以 QTableWidget 展示检测记录，支持按时间段/产品型号/检测结果筛选查询，
 * 支持将当前查询结果导出为 CSV 文件。
 * 查询和导出通过 HistoryService 完成，不直接依赖 data 层。
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/7/3
 * 项目已申请版权，请勿倒卖！
 */

#ifndef HISTORY_DIALOG_HPP
#define HISTORY_DIALOG_HPP

#include <QDialog>                              /* QDialog 基类 */
#include <QTableWidget>                         /* 表格控件 */
#include <QPushButton>                          /* 按钮控件 */
#include <QDateEdit>                            /* 日期编辑控件 */
#include <QComboBox>                            /* 下拉框控件 */
#include <string>                               /* std::string */
#include <vector>                               /* std::vector */

#include "application/history_service/history_service.hpp"      /* 历史查询服务、inspection_record 类型 */

/**
 * HistoryDialog - 历史记录对话框（筛选 + 导出）
 */
class HistoryDialog : public QDialog
{
    Q_OBJECT

public:
    /**
     * @brief 构造函数：db_path 是 SQLite 数据库路径
     * @param db_path 数据库路径
     * @param parent 父窗口指针
     */
    HistoryDialog(const std::string &db_path, QWidget *parent = nullptr);
    ~HistoryDialog();

private slots:
    /**
     * @brief Search 按钮点击槽函数：根据筛选条件查询并刷新表格
     */
    void on_search_clicked();

    /**
     * @brief Export CSV 按钮点击槽函数：将当前查询结果导出为 CSV
     */
    void on_export_clicked();

    /**
     * @brief 表格行点击槽函数：弹出图片查看对话框
     * @param row 被点击的行索引
     * @param column 被点击的列索引（未使用）
     */
    void on_row_clicked(int row, int column);

private:
    /**
     * @brief 根据筛选控件构造查询条件并加载记录到表格
     */
    void load_records();

    /**
     * @brief 填充 Product 下拉框的产品型号选项
     */
    void populate_product_combo();

    std::string db_path_;       /* 数据库路径 */
    QTableWidget *table_;       /* 记录表格 */
    QPushButton *close_button_; /* 关闭按钮 */
    HistoryService history_service_;    /* 历史查询服务实例 */

    /* 筛选栏控件 */
    QDateEdit *start_date_;     /* 起始日期 */
    QDateEdit *end_date_;       /* 结束日期 */
    QComboBox *product_combo_;  /* 产品型号下拉框 */
    QComboBox *result_combo_;   /* 检测结果下拉框 */
    QPushButton *search_button_;    /* 查询按钮 */
    QPushButton *export_button_;    /* 导出按钮 */

    /* 查询结果缓存，供导出使用 */
    std::vector<inspection_record> last_records_;
};

#endif /* HISTORY_DIALOG_HPP */
