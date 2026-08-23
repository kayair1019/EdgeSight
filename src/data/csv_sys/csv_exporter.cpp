/**
 * CSV 导出模块接口实现。
 *
 * 该文件负责把检测记录导出为 UTF-8 CSV 报表，
 * 并对逗号、双引号等特殊字符做最小转义处理。
 * 
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/7/3
 * 项目已申请版权，请勿倒卖！    
 */

#include "data/csv_sys/csv_exporter.hpp"

#include <cerrno>
#include <fstream>
#include <sys/stat.h>

/**
 * escape_csv_field - 对单个 CSV 字段做转义
 * @field: 原始字段内容
 * @return: 适合写入 CSV 的字段内容
 */
static std::string escape_csv_field(const std::string &field)
{
    bool need_quotes = false;
    std::string escaped_field;
    char current_char = '\0';
    std::size_t index = 0;

    /*遍历字段内容，检查是否需要加引号*/
    for (index = 0; index < field.size(); ++index)
    {
        current_char = field[index];
        /*检查当前字符是否需要加引号*/
        if (current_char == ',' || current_char == '"' || current_char == '\n' || current_char == '\r')
        {
            need_quotes = true;
            break;
        }
    }

    /*如果字段内容不需要加引号，则直接返回原始字段*/
    if (!need_quotes)
    {
        return field;
    }

    escaped_field = "\"";//如果字段内容需要加引号，则在字段两端添加双引号，并对内部的双引号进行转义处理
    /*遍历字段内容，处理内部的双引号*/
    for (index = 0; index < field.size(); ++index)
    {
        current_char = field[index];
        if (current_char == '"')/*如果当前字符是双引号，则需要进行转义处理*/
        {
            escaped_field += "\"\"";
        }
        else
        {
            escaped_field += current_char;
        }
    }

    /*举例：原始字段 hello,world：
    *因为有逗号，需要加引号
    *输出为 "hello,world"
    *原始字段 She said "OK"：
    *因为有双引号，需要加引号
    *内部双引号要变成 ""
    *输出为 "She said ""OK""" */
    escaped_field += "\"";
    return escaped_field;
}

/**
 * @brief 确保 csv 输出目录存在，若不存在则创建
 * @param dir_path 需要创建的目录路径
 * @return 成功返回 0，失败返回 -1
 */
static int ensure_csv_directory(const std::string &dir_path)
{
    struct stat path_stat{};

    /* 尝试创建目录，权限为 rwxr-xr-x */
    if (mkdir(dir_path.c_str(), 0755) != 0)
    {
        /* 如果目录已存在且为目录类型，视为成功 */
        if (errno == EEXIST && stat(dir_path.c_str(), &path_stat) == 0 && S_ISDIR(path_stat.st_mode))
        {
            return 0;
        }
        return -1;
    }

    return 0;
}


/**
 * @brief 将检测记录导出为 CSV 文件，自动创建 csv 目录并存放其中
 * @param csv_filename CSV 文件名（仅文件名，不含路径）
 * @param records 待导出的检测记录列表
 * @return 成功返回 0，失败返回 -1
 */
int export_records_to_csv(const std::string &csv_filename,
                          const std::vector<inspection_record> &records)
{
    const std::string csv_dir = "csv";
    std::string full_path;
    std::size_t index = 0;
    const inspection_record *record = nullptr; /* 定义指针变量，用于在循环中指向当前处理的检测记录 */

    /* 校验文件名不包含路径分隔符，防止路径穿越 */
    if (csv_filename.empty() || csv_filename.find('/') != std::string::npos
        || csv_filename.find('\\') != std::string::npos)
    {
        return -1;
    }

    /* 确保 csv 目录存在 */
    if (ensure_csv_directory(csv_dir) != 0)
    {
        return -1;
    }

    /* 拼接完整输出路径：csv/<文件名> */
    full_path = csv_dir + "/" + csv_filename;

    std::ofstream output(full_path.c_str());/*打开输出文件流，准备写入 CSV 数据*/

    if (!output.is_open())
    {
        return -1;
    }

    /* 写入 CSV 表头 */
    output << "inspected_at,product_code,result,failure_reason,operator_name,recipe_version,image_path,shift,work_order\n";

    for (index = 0; index < records.size(); ++index)
    {
        record = &records[index];
        /* 写入单条记录 */
        output << escape_csv_field(record->inspected_at) << ","
               << escape_csv_field(record->product_code) << ","
               << (record->pass ? "OK" : "NG") << ","
               << escape_csv_field(record->failure_reason) << ","
               << escape_csv_field(record->operator_name) << ","
               << escape_csv_field(record->recipe_version) << ","
               << escape_csv_field(record->image_path) << ","
               << escape_csv_field(record->shift) << ","
               << escape_csv_field(record->work_order) << "\n";
    }

    return output.good() ? 0 : -1;
}