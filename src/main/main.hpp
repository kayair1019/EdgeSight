/*
 *main函数头文件
 *
 * 该文件定义 CLI 入口所需的公共类型、常量和 include。
 * detect 和 query 子命令已委托给 cli_handlers/command_handlers，
 * 此处仅保留 export 子命令的依赖。
 *
 *作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 *闲鱼号：tb43915564
 *修改日期：2026/5/30
 *项目已申请版权，请勿倒卖！    
 */
#ifndef MAIN_HPP
#define MAIN_HPP

#include <iostream>
#include <string>
#include <vector>

#include "core/command_parse/command_line.hpp"
#include "core/exit_codes.hpp"               /* 退出码常量 */
#include "data/csv_sys/csv_exporter.hpp"
#include "data/database_sys/record_repository.hpp"
#include "data/logger_sys/logger.hpp"              /* 日志系统 */


/****如果在cmake中没有定义该宏，就用下方的备选，以降低与cmake文件的耦合*****/
#ifndef VISION_DEFAULT_RECIPE_PATH
    #define VISION_DEFAULT_RECIPE_PATH "demo_recipe.json"/*默认的配方文件路径，不指定命令行参数，自己会使用该文件*/
#endif

#ifndef VISION_DEFAULT_DB_PATH
    #define VISION_DEFAULT_DB_PATH "vision_records.db"/*默认的 SQLite 数据库文件路径，不指定命令行参数，自己会创建成该数据库*/
#endif
/****如果在cmake中没有定义该宏，就用下方的备选，以降低与cmake文件的耦合*****/



#endif // MAIN_HPP