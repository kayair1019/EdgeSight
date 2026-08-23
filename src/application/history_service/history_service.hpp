/*
 * history_service.hpp - 历史查询服务头文件
 *
 * 该文件声明 HistoryService：包装 initialize_record_repository()、
 * prepare_record_repository_for_read()、query_records()，
 * 使上层调用者无需直接依赖 data 层接口。
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/5/30
 * 项目已申请版权，请勿倒卖！
 */

#ifndef HISTORY_SERVICE_HPP
#define HISTORY_SERVICE_HPP

#include <string>
#include <vector>

#include "data/database_sys/record_repository.hpp"

/* 通用服务状态，用于初始化等操作的结果 */
typedef struct {
    bool success;                   /* 操作是否成功 */
    std::string error_message;      /* 失败时的错误信息 */
} service_status;

/* 历史查询结果，包含记录列表和错误信息 */
typedef struct {
    bool success;                               /* 查询是否成功 */
    std::vector<inspection_record> records;      /* 查询到的记录列表 */
    std::string error_message;                  /* 失败时的错误信息 */
} history_query_result;

/**
 * HistoryService - 历史查询服务
 *
 * 包装底层数据库初始化与查询接口，
 * 让 UI 和 CLI 只依赖 application 层。
 */
class HistoryService
{
public:
    /**
     * @brief 初始化检测记录数据库
     * @param db_path SQLite 数据库文件路径
     * @return 操作状态，包含成功标志和错误信息
     */
    service_status initialize_repository(const std::string &db_path) const;

    /**
     * @brief 查询历史检测记录
     * @param db_path SQLite 数据库文件路径
     * @param condition 查询条件
     * @return 查询结果，包含记录列表和错误信息
     */
    history_query_result query_history(const std::string &db_path,
                                       const record_query_condition &condition) const;

    /**
     * @brief 获取数据库中所有去重的产品型号列表
     * @param db_path SQLite 数据库文件路径
     * @return 产品型号列表（含 "All" 首项），查询失败时仅含 "All"
     */
    std::vector<std::string> get_product_codes(const std::string &db_path) const;

    /**
     * @brief 将检测记录导出为 CSV 文件（应用层封装）
     * @param csv_filename CSV 文件名（仅文件名，不含路径）
     * @param records 待导出的检测记录列表
     * @return 操作状态，包含成功标志和错误信息
     */
    service_status export_records(const std::string &csv_filename,
                                  const std::vector<inspection_record> &records) const;
};

#endif /* HISTORY_SERVICE_HPP */
