/**
 * 命令行版标签检测 demo
 *
 * 该文件负责串联检测、查询和 CSV 导出三类命令行流程，
 * 作为当前边缘视觉终端原型的统一入口。
 * detect 和 query 子命令已委托给 cli_handlers/command_handlers 处理，
 * export 子命令仍在此文件内直接实现。
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/5/30
 * 项目已申请版权，请勿倒卖！
 **/
#include "main.hpp"
#include "cli_handlers/command_handlers.hpp"

/**
 * run_export_mode - 执行 CSV 导出流程
 * @param db_path SQLite 数据库路径
 * @param csv_path CSV 文件输出路径
 * @param condition 查询条件
 * @return VISION_EXIT_OK / VISION_EXIT_ERROR
 */
static int run_export_mode(const std::string &db_path,
                           const std::string &csv_path,
                           const record_query_condition &condition)
{
    std::vector<inspection_record> records;

    /*校验数据库是否可用*/
    if (prepare_record_repository_for_read(db_path) != 0)
    {
        LOG_PRINT_ERR("main","database not available or incompatible: %s\n", db_path.c_str());
        std::cerr << "[ERR] database not available or incompatible: " << db_path << std::endl;
        return VISION_EXIT_ERROR;
    }

    /*查询检测记录*/
    if (query_records(db_path, condition, records) != 0)
    {
        LOG_PRINT_ERR("main","failed to query inspection records: %s\n", db_path.c_str());
        std::cerr << "[ERR] failed to query inspection records: " << db_path << std::endl;
        return VISION_EXIT_ERROR;
    }

    /*导出查询结果到 CSV 文件*/
    if (export_records_to_csv(csv_path, records) != 0)
    {
        LOG_PRINT_ERR("main","failed to export records to CSV: %s\n", csv_path.c_str());
        std::cerr << "[ERR] failed to export records to CSV: " << csv_path << std::endl;
        return VISION_EXIT_ERROR;
    }

    std::cout << "CSV 导出完成: csv/" << csv_path << std::endl;
    std::cout << "导出条数:     " << records.size() << std::endl;
    return VISION_EXIT_OK;
}

/* ---- 主程序入口 ---- */
int main(int argc, char **argv)
{
    init_logger();                                  /* 启动日志系统 */

    parsed_command_line command{};                  /* 解析命令行参数 */

    if (!parse_command_line(argc, argv, command))   /* 解析命令行参数失败 */
    {
        /* 打印错误信息 */
        if (!command.error_message.empty())
        {
            std::cerr << command.error_message << std::endl;
        }

        /* 打印 usage 文本 */
        if (!command.usage_message.empty())
        {
            std::cerr << command.usage_message << std::endl;
        }

        shutdown_logger();
        return VISION_EXIT_ERROR;
    }

    if (command.command_type == VISION_COMMAND_DETECT) /* 执行 detect 子命令流程 */
    {
        /*通过 handler 执行检测，内部复用 application service*/
        int result = handle_detect_command(command.detect_options, std::cout);
        shutdown_logger();
        return result;
    }

    if (command.command_type == VISION_COMMAND_QUERY) /* 执行 query 子命令流程 */
    {
        /*通过 handler 执行查询，内部复用 application service*/
        int result = handle_query_command(command.query_options, std::cout);
        shutdown_logger();
        return result;
    }

    if (command.command_type == VISION_COMMAND_EXPORT) /* 执行 export 子命令流程 */
    {
        /*导出查询结果到 CSV 文件*/
        int result = run_export_mode(command.export_options.db_path,       /*数据库路径*/
                               command.export_options.csv_path,         /*CSV 文件路径*/
                               command.export_options.query_condition); /*查询条件*/
        shutdown_logger();
        return result;
    }

    std::cerr << "[错误] 未识别的命令类型: " << static_cast<int>(command.command_type) << std::endl;
    shutdown_logger();
    return VISION_EXIT_ERROR;
}
