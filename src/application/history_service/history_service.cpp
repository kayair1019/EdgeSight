/*
 * history_service.cpp - 历史查询服务实现文件
 *
 * 该文件实现 HistoryService 的 initialize_repository 和 query_history，
 * 包装底层 record_repository 接口并返回结构化结果。
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/5/30
 * 项目已申请版权，请勿倒卖！
 */

#include "application/history_service/history_service.hpp"      /* 本模块接口 */

#include "data/logger_sys/logger.hpp"                      /* LOG_PRINT_ERR */
#include "data/csv_sys/csv_exporter.hpp"             /* export_records_to_csv */

/**
 * @brief 初始化检测记录数据库
 * @param db_path SQLite 数据库文件路径
 * @return 操作状态，包含成功标志和错误信息
 */
service_status HistoryService::initialize_repository(const std::string &db_path) const
{
    service_status status{};

    /* 调用底层数据库初始化接口 */
    status.success = initialize_record_repository(db_path) == 0;
    if (!status.success)
    {
        LOG_PRINT_ERR("application", "database initialization failed\n");
        status.error_message = "database initialization failed";
    }

    return status;
}

/**
 * @brief 查询历史检测记录
 * @param db_path SQLite 数据库文件路径
 * @param condition 查询条件
 * @return 查询结果，包含记录列表和错误信息
 */
history_query_result HistoryService::query_history(const std::string &db_path,
                                                   const record_query_condition &condition) const
{
    history_query_result result{};

    /* 先校验数据库是否可用于只读查询 */
    if (prepare_record_repository_for_read(db_path) != 0)
    {
        LOG_PRINT_ERR("application", "database does not exist or schema is incompatible\n");
        result.success = false;
        result.error_message = "database does not exist or schema is incompatible";
        return result;
    }

    /* 按条件查询检测记录 */
    result.success = query_records(db_path, condition, result.records) == 0;
    if (!result.success)
    {
        LOG_PRINT_ERR("application", "query records failed\n");
        result.error_message = "query records failed";
    }

    return result;
}

/**
 * @brief 获取数据库中所有去重的产品型号列表
 * @param db_path SQLite 数据库文件路径
 * @return 产品型号列表（含 "All" 首项），查询失败时仅含 "All"
 */
std::vector<std::string> HistoryService::get_product_codes(const std::string &db_path) const
{
    std::vector<std::string> codes;

    /* 首项始终为 "All" */
    codes.push_back("All");

    /* 调用数据层查询去重产品型号 */
    std::vector<std::string> products;
    if (query_distinct_products(db_path, products) != 0)
    {
        LOG_PRINT_ERR("application", "query distinct products failed\n");
        return codes;
    }

    /* 将查询结果追加到列表 */
    for (std::size_t index = 0; index < products.size(); ++index)
    {
        codes.push_back(products[index]);
    }

    return codes;
}

/**
 * @brief 将检测记录导出为 CSV 文件（应用层封装）
 * @param csv_filename CSV 文件名（仅文件名，不含路径）
 * @param records 待导出的检测记录列表
 * @return 操作状态，包含成功标志和错误信息
 */
service_status HistoryService::export_records(const std::string &csv_filename,
                                              const std::vector<inspection_record> &records) const
{
    service_status status{};
    status.success = false;  /* 显式初始化，不依赖零初始化语义 */

    /* 调用数据层 CSV 导出函数 */
    if (export_records_to_csv(csv_filename, records) != 0)
    {
        LOG_PRINT_ERR("application", "CSV export failed\n");
        status.success = false;
        status.error_message = "CSV export failed";
        return status;
    }

    status.success = true;
    return status;
}
