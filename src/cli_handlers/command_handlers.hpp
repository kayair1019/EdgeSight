/*
 * command_handlers.hpp - CLI 命令处理函数头文件
 *
 * 该文件声明 detect 和 query 两个 CLI 处理函数，
 * 内部复用 application service 完成业务闭环，
 * 同时保留现有 stdout 文本输出行为。
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/5/30
 * 项目已申请版权，请勿倒卖！
 */

#ifndef COMMAND_HANDLERS_HPP
#define COMMAND_HANDLERS_HPP

#include <ostream>

#include "core/command_parse/command_line.hpp"                	/* detect_command_options, query_command_options */
#include "core/exit_codes.hpp"                   				/* VISION_EXIT_OK / NG / ERROR */
#include "application/history_service/history_service.hpp"      /* 历史查询服务 */
#include "application/inspection_service/inspection_service.hpp"   /* 检测服务 */
#include "application/recipe_service/recipe_service.hpp"       	/* 配方加载服务 */

/**
 * @brief 处理 detect 子命令：执行单图或目录批量检测
 * @param options detect 命令选项
 * @param output 标准输出流
 * @return VISION_EXIT_OK / VISION_EXIT_NG / VISION_EXIT_ERROR
 */
int handle_detect_command(const detect_command_options &options,
                          std::ostream &output);

/**
 * @brief 处理 query 子命令：查询历史检测记录
 * @param options query 命令选项
 * @param output 标准输出流
 * @return VISION_EXIT_OK / VISION_EXIT_ERROR
 */
int handle_query_command(const query_command_options &options,
                         std::ostream &output);

#endif /* COMMAND_HANDLERS_HPP */
