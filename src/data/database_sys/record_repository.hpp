/**
 * 检测记录仓储接口定义。
 *
 * 该文件负责声明 SQLite 检测记录的初始化、写入和查询接口，
 * 让命令行程序和后续界面模块都通过统一数据服务访问检测历史。
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/7/4
 * 项目已申请版权，请勿倒卖！
 */

#ifndef RECORD_REPOSITORY_HPP
#define RECORD_REPOSITORY_HPP

#include <string>
#include <vector>

#include <sqlite3.h>

#include <fstream>
#include <string>

/**
 * inspection_record - 单条检测记录模型
 */
struct inspection_record
{
    std::string inspected_at;   /* 检测时间 */
    std::string product_code;   /* 产品编码 */
    bool pass = false;          /* 总结果 */
    std::string failure_reason; /* 失败原因，OK 时可为空字符串 */
    std::string operator_name;  /* 操作者名称 */
    std::string recipe_version; /* 配方版本 */
    std::string image_path;     /* 关联图片路径 */
    std::string shift;          /* 班次，如 "day" / "night" */
    std::string work_order;     /* 工单号，操作员手动输入 */
};

/**
 * record_query_condition - 检测记录查询条件
 */
struct record_query_condition
{
    bool filter_by_pass = false;         /* 是否按检测结果过滤 */
    bool pass_value = false;             /* 过滤的检测结果 */
    bool filter_by_product_code = false; /* 是否按产品型号过滤 */
    std::string product_code;           /* 过滤的产品型号 */
    bool filter_by_start_time = false;   /* 是否按开始时间过滤 */
    std::string start_time;                 /* 起始时间，含边界 */
    bool filter_by_end_time = false;     /* 是否按结束时间过滤 */
    std::string end_time;                 /* 结束时间，含边界 */
    int limit = 0;                         /* 最大返回条数，<= 0 表示不限制 */
};

/**
 * initialize_record_repository - 初始化检测记录数据库
 * @db_path: SQLite 数据库文件路径
 * @return: 成功返回 0，失败返回 -1
 */
int initialize_record_repository(const std::string &db_path);

/**
 * prepare_record_repository_for_read - 校验数据库是否可用于只读查询
 * @db_path: SQLite 数据库文件路径
 * @return:  数据库存在且表结构兼容返回 0，否则返回 -1
 */
int prepare_record_repository_for_read(const std::string &db_path);

/**
 * save_record - 保存一条检测记录
 * @db_path: SQLite 数据库文件路径
 * @record:  待保存的检测记录
 * @return: 成功返回 0，失败返回 -1
 */
int save_record(const std::string &db_path, const inspection_record &record);

/**
 * query_records - 按条件查询检测记录
 * @db_path:    SQLite 数据库文件路径
 * @condition:  查询条件
 * @records:    输出记录列表
 * @return: 成功返回 0，失败返回 -1
 */
int query_records(const std::string &db_path,
                  const record_query_condition &condition,
                  std::vector<inspection_record> &records);

/**
 * count_records - 统计检测记录总数
 * @db_path: SQLite 数据库文件路径
 * @count:   输出记录总数
 * @return: 成功返回 0，失败返回 -1
 */
int count_records(const std::string &db_path, int &count);

/**
 * execute_sql - 执行一段不返回结果集的 SQL 语句
 * @db:  数据库句柄
 * @sql: 待执行 SQL
 * @return: 成功返回 0，失败返回 -1
 */
static int execute_sql(sqlite3 *db, const char *sql);

/**
 * read_column_text - 读取结果集中的字符串列
 * @statement:    结果集语句句柄
 * @column_index: 列下标
 * @return:       转换后的字符串
 */
static std::string read_column_text(sqlite3_stmt *statement, int column_index);

/**
 * @brief 查询数据库中所有去重的产品型号
 * @param db_path SQLite 数据库文件路径
 * @param products 输出产品型号列表
 * @return 成功返回 0，失败返回 -1
 */
int query_distinct_products(const std::string &db_path,
                            std::vector<std::string> &products);

#endif // RECORD_REPOSITORY_HPP