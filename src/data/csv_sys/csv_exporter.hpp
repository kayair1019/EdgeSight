/**
 * CSV 导出模块接口定义。
 *
 * 该文件负责声明检测记录导出为 CSV 报表的接口，
 * 让主程序和后续界面模块复用同一份导出逻辑。
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/7/4
 * 项目已申请版权，请勿倒卖！
 */

#ifndef CSV_EXPORTER_HPP
#define CSV_EXPORTER_HPP

#include <string>
#include <vector>

#include "data/database_sys/record_repository.hpp"

/**
 * @brief 将检测记录导出为 CSV 文件，自动创建 csv 目录并存放其中
 * @param csv_filename CSV 文件名（仅文件名，不含路径）
 * @param records 待导出的检测记录列表
 * @return 成功返回 0，失败返回 -1
 */
int export_records_to_csv(const std::string &csv_filename,
                          const std::vector<inspection_record> &records);

#endif // CSV_EXPORTER_HPP