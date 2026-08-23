/**
 * 检测记录仓储接口实现。
 *
 * 该文件负责使用 SQLite 完成检测记录表的创建、插入和查询，
 * 为后续的本地追溯功能提供稳定的数据入口。
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/7/4
 * 项目已申请版权，请勿倒卖！
 */

#include "data/database_sys/record_repository.hpp"

#include "data/logger_sys/logger.hpp"              /* LOG_PRINT_ERR */


/**
 * has_column - 检查数据表是否已存在指定列
 * @db: 数据库句柄
 * @column_name: 需要检查的列名
 * @return: 存在返回 true，不存在返回 false
 */
static bool has_column(sqlite3 *db, const char *column_name)
{
    sqlite3_stmt *statement = nullptr;
    int step_result = SQLITE_DONE;
    bool found = false;
    const char *sql = "PRAGMA table_info(inspection_records);";/*定义 SQL 语句，用于获取表信息*/

    /*将 SQL 语句转换成预编译语句statement */
    if (sqlite3_prepare_v2(db, sql, -1, &statement, nullptr) != SQLITE_OK)
    {
        return false;
    }

    while (true)
    {
        step_result = sqlite3_step(statement);  /* 执行预编译语句，获取下一行结果 */
        if (step_result != SQLITE_ROW)          /* 如果没有更多行，退出循环 */
        {
            break;
        }

        /* 检查当前列名是否与目标列名匹配 */
        if (read_column_text(statement, 1) == column_name)
        {
            found = true;//如果找到匹配的列名，设置 found 为 true 并退出循环
            break;
        }
    }

    sqlite3_finalize(statement);//释放预编译语句占用的资源
    return found;
}

/**
 * ensure_column_exists - 为旧数据库补齐缺失列
 * @db: 数据库句柄
 * @column_name: 需要补齐的列名
 * @column_definition: ALTER TABLE 使用的列定义
 * @return: 成功返回 0，失败返回 -1
 */
static int ensure_column_exists(sqlite3 *db,
                                const char *column_name,
                                const char *column_definition)
{
    std::string sql;

    /* 检查列是否存在，如果存在则无需补齐 */
    if (has_column(db, column_name))
    {
        return 0;
    }

    sql = std::string("ALTER TABLE inspection_records ADD COLUMN ") + column_definition + ";";
    return execute_sql(db, sql.c_str());
}

/**
 * append_condition_clause - 为查询 SQL 追加过滤条件
 * @sql: SQL 字符串
 * @has_where: 是否已经追加过 WHERE 子句
 * @clause: 具体过滤条件
 */
static void append_condition_clause(std::string &sql,
                                    bool &has_where,
                                    const char *clause)
{
    if (!has_where)
    {
        sql += " WHERE ";
        has_where = true;
    }
    else
    {
        sql += " AND ";
    }

    sql += clause;
}

/**
 * database_file_exists - 判断数据库文件是否已存在
 * @db_path: 数据库路径
 * @return:  文件存在返回 true，否则返回 false
 */
static bool database_file_exists(const std::string &db_path)
{
    std::ifstream input(db_path.c_str());
    return input.good();
}

/**
 * open_database_with_flags - 按指定模式打开 SQLite 数据库
 * @db_path: 数据库路径
 * @flags:   sqlite3_open_v2 打开标志
 * @db:      输出数据库句柄
 * @return:  成功返回 0，失败返回 -1
 */
static int open_database_with_flags(const std::string &db_path,
                                    int flags,
                                    sqlite3 **db)
{
    /*打开或者创建数据库*/
    if (sqlite3_open_v2(db_path.c_str(), db, flags, nullptr) != SQLITE_OK)
    {
        if (*db != nullptr)
        {
            sqlite3_close(*db);
            *db = nullptr;
        }

        return -1;
    }

    return 0;
}

/**
 * open_database_for_write - 以可写模式打开 SQLite 数据库
 * @db_path: 数据库路径
 * @db:      输出数据库句柄
 * @return:  成功返回 0，失败返回 -1
 */
static int open_database_for_write(const std::string &db_path, sqlite3 **db)
{
    return open_database_with_flags(db_path,
                                    SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE,
                                    db);
}

/**
 * open_database_for_read - 以只读模式打开 SQLite 数据库
 * @db_path: 数据库路径
 * @db:      输出数据库句柄
 * @return:  成功返回 0，失败返回 -1
 */
static int open_database_for_read(const std::string &db_path, sqlite3 **db)
{
    return open_database_with_flags(db_path,
                                    SQLITE_OPEN_READONLY,
                                    db);
}

/**
 * execute_sql - 执行一段不返回结果集的 SQL 语句
 * @db:  数据库句柄
 * @sql: 待执行 SQL
 * @return: 成功返回 0，失败返回 -1
 */
static int execute_sql(sqlite3 *db, const char *sql)
{
    char *error_message = nullptr;

    /*执行SQL语句，第三个参数为回调函数，第四个参数为回调函数的第一个参数，第五个参数为错误信息*/
    if (sqlite3_exec(db, sql, nullptr, nullptr, &error_message) != SQLITE_OK)
    {
        sqlite3_free(error_message);// 释放错误信息字符串的内存
        return -1;
    }

    return 0;
}

/**
 * read_column_text - 读取结果集中的字符串列
 * @statement:    结果集语句句柄
 * @column_index: 列下标
 * @return:       转换后的字符串
 */
static std::string read_column_text(sqlite3_stmt *statement, int column_index)
{
    const unsigned char *text = sqlite3_column_text(statement, column_index);

    if (text == nullptr)
    {
        return "";
    }

    return reinterpret_cast<const char *>(text);// 将 unsigned char* 转换为 std::string
}

/**
 * initialize_record_repository - 初始化检测记录数据库
 * @db_path: SQLite 数据库文件路径
 * @return: 成功返回 0，失败返回 -1
 */
int initialize_record_repository(const std::string &db_path)
{
    sqlite3 *db = nullptr;
    int ret = 0;

    /* 打开或创建数据库 */
    if (open_database_for_write(db_path, &db) != 0)
    {
        return -1;
    }

    /* 创建检测记录表的 SQL 语句 */
    const char *create_table_sql =
        "CREATE TABLE IF NOT EXISTS inspection_records ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT, "
        "inspected_at TEXT NOT NULL, "
        "product_code TEXT NOT NULL, "
        "result_pass INTEGER NOT NULL, "
        "failure_reason TEXT NOT NULL, "
        "operator_name TEXT NOT NULL DEFAULT '', "
        "recipe_version TEXT NOT NULL, "
        "image_path TEXT NOT NULL DEFAULT '',"
        "shift TEXT NOT NULL DEFAULT 'day', "
        "work_order TEXT NOT NULL DEFAULT ''"
        ");";

    /* 执行创建表的 SQL 语句，如果执行失败则返回 -1 */
    ret = execute_sql(db, create_table_sql);

    if (ret == 0)
    {
        /* 确保 recipe_version 列存在，如果不存在则创建 */
        ret = ensure_column_exists(db,
                                   "recipe_version",
                                   "recipe_version TEXT NOT NULL DEFAULT ''");
    }

    if (ret == 0)
    {
        /* 确保 operator_name 列存在，如果不存在则创建 */
        ret = ensure_column_exists(db,
                                   "operator_name",
                                   "operator_name TEXT NOT NULL DEFAULT ''");
    }

    if (ret == 0)
    {
        /* 确保 image_path 列存在，如果不存在则创建 */
        ret = ensure_column_exists(db,
                                   "image_path",
                                   "image_path TEXT NOT NULL DEFAULT ''");
    }

    if (ret == 0)
    {
        /* 确保 shift 列存在，如果不存在则创建 */
        ret = ensure_column_exists(db,
                                   "shift",
                                   "shift TEXT NOT NULL DEFAULT 'day'");
    }

    if (ret == 0)
    {
        /* 确保 work_order 列存在，如果不存在则创建 */
        ret = ensure_column_exists(db,
                                   "work_order",
                                   "work_order TEXT NOT NULL DEFAULT ''");
    }

    sqlite3_close(db);/*关闭数据库*/
    return ret;
}

/**
 * prepare_record_repository_for_read - 校验数据库是否可用于只读查询
 * @db_path: SQLite 数据库文件路径
 * @return:  数据库存在且表结构兼容返回 0，否则返回 -1
 */
int prepare_record_repository_for_read(const std::string &db_path)
{
    sqlite3 *db = nullptr;
    sqlite3_stmt *statement = nullptr;
    const char *sql =
        "SELECT inspected_at, product_code, result_pass, failure_reason, operator_name, recipe_version, image_path, shift, work_order "
        "FROM inspection_records LIMIT 1;";

    if (!database_file_exists(db_path))
    {
        return -1;
    }

    if (open_database_for_read(db_path, &db) != 0)
    {
        return -1;
    }

    /* 准备 SQL 语句，如果准备失败则返回 -1 */
    if (sqlite3_prepare_v2(db, sql, -1, &statement, nullptr) != SQLITE_OK)
    {
        sqlite3_close(db);
        return -1;
    }

    sqlite3_finalize(statement);
    sqlite3_close(db);
    return 0;
}

/**
 * save_record - 保存一条检测记录
 * @db_path: SQLite 数据库文件路径
 * @record:  待保存的检测记录
 * @return: 成功返回 0，失败返回 -1
 */
int save_record(const std::string &db_path, const inspection_record &record)
{
    sqlite3 *db = nullptr;
    sqlite3_stmt *statement = nullptr;

    if (open_database_for_write(db_path, &db) != 0)/*打开 SQLite 数据库*/
    {
        return -1;
    }

    /*插入表，？代表占位符，表示插入前由程序动态提供具体值
    *有占位符时需使用绑定函数将值传入到预编译语句中，否则会导致 SQL 注入风险
    */
    const char *insert_sql =
        "INSERT INTO inspection_records("
        "inspected_at, product_code, result_pass, failure_reason, operator_name, recipe_version, image_path, shift, work_order"
        ") VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?);";

    /*准备函数，将SQL文本转换为预编译语句，SQLITE_OK表示准备成功*/
    if (sqlite3_prepare_v2(db, insert_sql, -1, &statement, nullptr) != SQLITE_OK)
    {
        sqlite3_close(db);/*关闭数据库*/
        return -1;
    }

    /*绑定函数，将参数传入到预编译语句的占位符，用于传递数据，表示
    将SQL语句的？填充成具体的值，1-5代表第几个？号 */
    if (sqlite3_bind_text(statement, 1, record.inspected_at.c_str(), -1, SQLITE_TRANSIENT) != SQLITE_OK ||
        sqlite3_bind_text(statement, 2, record.product_code.c_str(), -1, SQLITE_TRANSIENT) != SQLITE_OK ||
        sqlite3_bind_int(statement, 3, record.pass ? 1 : 0) != SQLITE_OK ||
        sqlite3_bind_text(statement, 4, record.failure_reason.c_str(), -1, SQLITE_TRANSIENT) != SQLITE_OK ||
        sqlite3_bind_text(statement, 5, record.operator_name.c_str(), -1, SQLITE_TRANSIENT) != SQLITE_OK ||
        sqlite3_bind_text(statement, 6, record.recipe_version.c_str(), -1, SQLITE_TRANSIENT) != SQLITE_OK ||
        sqlite3_bind_text(statement, 7, record.image_path.c_str(), -1, SQLITE_TRANSIENT) != SQLITE_OK ||
        sqlite3_bind_text(statement, 8, record.shift.c_str(), -1, SQLITE_TRANSIENT) != SQLITE_OK ||
        sqlite3_bind_text(statement, 9, record.work_order.c_str(), -1, SQLITE_TRANSIENT) != SQLITE_OK)
    {
        sqlite3_finalize(statement);/*销毁预编译语句对象，释放资源*/
        sqlite3_close(db);          /*关闭数据库*/
        return -1;
    }

    /*执行预编译语句，获取下一行结果*/
    if (sqlite3_step(statement) != SQLITE_DONE)// SQLITE_DONE 表示 SQL 语句执行成功且没有更多结果行可读
    {
        sqlite3_finalize(statement);
        sqlite3_close(db);
        return -1;
    }

    sqlite3_finalize(statement);    /*销毁预编译语句对象，释放资源*/    
    sqlite3_close(db);              /*关闭数据库*/
    return 0;
}

/**
 * query_records - 按条件查询检测记录
 * @db_path:    SQLite 数据库文件路径
 * @condition:  查询条件
 * @records:    输出记录列表
 * @return: 成功返回 0，失败返回 -1
 */
int query_records(const std::string &db_path,
                  const record_query_condition &condition,
                  std::vector<inspection_record> &records)
{
    sqlite3 *db = nullptr;
    sqlite3_stmt *statement = nullptr;
    int step_result = SQLITE_DONE;
    bool has_where = false;

    /*构建查询SQL语句，根据条件动态添加过滤和限制*/
    std::string sql =
        "SELECT inspected_at, product_code, result_pass, failure_reason, operator_name, recipe_version, image_path, shift, work_order "
        "FROM inspection_records";
    int bind_index = 1;

    records.clear();// 清空输出列表，防止影响调用者数据

    if (condition.filter_by_pass)
    {
        /*根据条件动态添加过滤子句*/
        append_condition_clause(sql, has_where, "result_pass = ?");
    }

    if (condition.filter_by_product_code)
    {
        /*根据条件动态添加过滤子句*/
        append_condition_clause(sql, has_where, "product_code = ?");
    }

    if (condition.filter_by_start_time)
    {
        /*根据条件动态添加过滤子句*/
        append_condition_clause(sql, has_where, "inspected_at >= ?");
    }

    if (condition.filter_by_end_time)
    {
        /*根据条件动态添加过滤子句*/
        append_condition_clause(sql, has_where, "inspected_at <= ?");
    }

    sql += " ORDER BY id DESC";         // 按照 id 降序排序，保证最新记录在前

    if (condition.limit > 0)
    {
        sql += " LIMIT ?";              // 根据条件限制返回记录数量，?占位符由绑定函数填充
    }

    if (open_database_for_read(db_path, &db) != 0)
    {
        return -1;
    }

    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &statement, nullptr) != SQLITE_OK)
    {
        sqlite3_close(db);
        return -1;
    }

    if (condition.filter_by_pass)
    {
        /*绑定函数，将参数传入到预编译语句的占位符，用于传递数据 */
        if (sqlite3_bind_int(statement, bind_index, condition.pass_value ? 1 : 0) != SQLITE_OK)
        {
            sqlite3_finalize(statement);
            sqlite3_close(db);
            return -1;
        }

        bind_index += 1;
    }

    if (condition.filter_by_product_code)
    {
        /*绑定函数，将参数传入到预编译语句的占位符，用于传递数据 */
        if (sqlite3_bind_text(statement, bind_index, condition.product_code.c_str(), -1, SQLITE_TRANSIENT) != SQLITE_OK)
        {
            sqlite3_finalize(statement);
            sqlite3_close(db);
            return -1;
        }

        bind_index += 1;
    }

    if (condition.filter_by_start_time)
    {
        /*绑定函数，将参数传入到预编译语句的占位符，用于传递数据 */
        if (sqlite3_bind_text(statement, bind_index, condition.start_time.c_str(), -1, SQLITE_TRANSIENT) != SQLITE_OK)
        {
            sqlite3_finalize(statement);
            sqlite3_close(db);
            return -1;
        }

        bind_index += 1;
    }

    if (condition.filter_by_end_time)
    {
        /*绑定函数，将参数传入到预编译语句的占位符，用于传递数据 */
        if (sqlite3_bind_text(statement, bind_index, condition.end_time.c_str(), -1, SQLITE_TRANSIENT) != SQLITE_OK)
        {
            sqlite3_finalize(statement);
            sqlite3_close(db);
            return -1;
        }

        bind_index += 1;
    }

    if (condition.limit > 0)
    {
        if (sqlite3_bind_int(statement, bind_index, condition.limit) != SQLITE_OK)
        {
            sqlite3_finalize(statement);
            sqlite3_close(db);
            return -1;
        }
    }

    /*通常将sqlite3_prepare_v2和sqlite3_step结合使用，用于遍历查询结果集
    *假如一个数据库中有三条记录，每条记录包含statement中定义的字段，那就可以遍历
    *每一条记录，通过sqlite3_step获取每一行数据，直到没有更多行可读，就退出循环
    */
    while (true)
    {
        step_result = sqlite3_step(statement);// 执行预编译语句，获取下一行结果

        if (step_result != SQLITE_ROW)// 没有更多行可读，退出循环
        {
            break;
        }

        inspection_record record{};

        record.inspected_at = read_column_text(statement, 0);   // 读取检测时间
        record.product_code = read_column_text(statement, 1);   // 读取产品编码
        record.pass = (sqlite3_column_int(statement, 2) == 1);  // 读取检测结果，转换为布尔值
        record.failure_reason = read_column_text(statement, 3); // 读取失败原因
        record.operator_name = read_column_text(statement, 4);  // 读取操作者名称
        record.recipe_version = read_column_text(statement, 5); // 读取配方版本
        record.image_path = read_column_text(statement, 6);     // 读取关联图片路径
        record.shift = read_column_text(statement, 7);        // 读取班次 
        record.work_order = read_column_text(statement, 8);   // 读取工单号 
        records.push_back(record);
    }

    if (step_result != SQLITE_DONE)// 检查循环结束的原因，如果不是正常结束则表示查询过程中发生了错误
    {
        sqlite3_finalize(statement);
        sqlite3_close(db);
        return -1;
    }

    sqlite3_finalize(statement);
    sqlite3_close(db);
    return 0;
}

/**
 * count_records - 统计检测记录总数
 * @db_path: SQLite 数据库文件路径
 * @count:   输出记录总数
 * @return: 成功返回 0，失败返回 -1
 */
int count_records(const std::string &db_path, int &count)
{
    sqlite3 *db = nullptr;
    sqlite3_stmt *statement = nullptr;
    int step_result = SQLITE_DONE;
    const char *sql = "SELECT COUNT(*) FROM inspection_records;";/*统计记录总数的 SQL 语句*/

    count = 0;

    if (open_database_for_read(db_path, &db) != 0)
    {
        return -1;
    }

    if (sqlite3_prepare_v2(db, sql, -1, &statement, nullptr) != SQLITE_OK)
    {
        sqlite3_close(db);
        return -1;
    }

    step_result = sqlite3_step(statement);
    if (step_result != SQLITE_ROW)
    {
        sqlite3_finalize(statement);
        sqlite3_close(db);
        return -1;
    }

    count = sqlite3_column_int(statement, 0);/* 从结果集中读取统计结果 */
    sqlite3_finalize(statement);            /*释放预编译语句占用的资源*/
    sqlite3_close(db);                      /*关闭数据库*/
    return 0;
}

/**
 * @brief 查询数据库中所有去重的产品型号
 * @param db_path SQLite 数据库文件路径
 * @param products 输出产品型号列表
 * @return 成功返回 0，失败返回 -1
 */
int query_distinct_products(const std::string &db_path,
                            std::vector<std::string> &products)
{
    sqlite3 *db = nullptr;
    sqlite3_stmt *statement = nullptr;
    int step_result = SQLITE_DONE;
    const char *sql =
        "SELECT DISTINCT product_code FROM inspection_records ORDER BY product_code;";

    products.clear();

    /*校验数据库是否可用于只读查询*/
    if (prepare_record_repository_for_read(db_path) != 0)
    {
        LOG_PRINT_ERR("data", "database not ready for distinct products query\n");
        return -1;
    }

    /*校验成功后重新打开数据库*/
    if (open_database_for_read(db_path, &db) != 0)
    {
        LOG_PRINT_ERR("data", "failed to open database for distinct products query\n");
        return -1;
    }

    /*准备 SQL 语句*/
    if (sqlite3_prepare_v2(db, sql, -1, &statement, nullptr) != SQLITE_OK)
    {
        LOG_PRINT_ERR("data", "failed to prepare distinct products SQL\n");
        sqlite3_close(db);
        return -1;
    }

    /* 遍历查询结果 */
    while (true)
    {
        step_result = sqlite3_step(statement);
        if (step_result != SQLITE_ROW)
        {
            break;
        }
        /* 读取每个去重的产品型号 */
        products.push_back(read_column_text(statement, 0));
    }

    if (step_result != SQLITE_DONE)
    {
        LOG_PRINT_ERR("data", "distinct products query step failed\n");
        sqlite3_finalize(statement);
        sqlite3_close(db);
        return -1;
    }

    sqlite3_finalize(statement);
    sqlite3_close(db);
    return 0;
}