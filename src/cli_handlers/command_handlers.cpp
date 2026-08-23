/*
 * command_handlers.cpp - CLI 命令处理函数实现文件
 *
 * 该文件实现 detect 和 query 两个 CLI 处理函数，
 * 内部复用 RecipeService、HistoryService、InspectionService 完成业务闭环，
 * 保持与原有 main.cpp 一致的 stdout 文本输出格式。
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/6/22
 * 项目已申请版权，请勿倒卖！
 */

#include "cli_handlers/command_handlers.hpp"             /* 本模块接口 */

#include <iostream>                             /* std::ostream */

#include <opencv2/imgcodecs.hpp>                /* cv::imread */

#include "data/logger_sys/logger.hpp"                      /* LOG_PRINT_ERR */
#include "core/detect_parse/detect_input_resolver.hpp"        /* resolve_detect_input_paths */

/**
 * @brief 将命令行覆盖参数应用到配方的第一个检测点
 * @param recipe 待修改的配方
 * @param roi ROI 区域
 * @param threshold 判定阈值
 */
static void apply_override_to_first_checkpoint(recipe_config &recipe,
                                               const cv::Rect &roi,
                                               double threshold)
{
    recipe.checkpoints[0].roi.x = roi.x;
    recipe.checkpoints[0].roi.y = roi.y;
    recipe.checkpoints[0].roi.width = roi.width;
    recipe.checkpoints[0].roi.height = roi.height;
    recipe.checkpoints[0].threshold = threshold;
}

/**
 * @brief 打印单图检测结果到输出流
 * @param output 输出流
 * @param recipe 检测配方（用于获取 ROI 和阈值信息）
 * @param result 检测结果
 */
static void print_result(std::ostream &output,
                         const recipe_config &recipe,
                         const inspection_result &result)
{
    std::size_t index = 0;

    for (index = 0; index < result.items.size(); ++index)
    {
        const checkpoint_config &checkpoint = recipe.checkpoints[index];
        const inspection_item_result &item = result.items[index];

        output << "detect item:       " << item.name << std::endl;
        output << "ROI area:     (" << checkpoint.roi.x << ", " << checkpoint.roi.y << ", "
               << checkpoint.roi.width << ", " << checkpoint.roi.height << ")" << std::endl;
        output << "Detection score: " << item.score << std::endl;
        output << "detection threshold: " << item.threshold << std::endl;
        output << "detection result: " << (item.pass ? "OK" : "NG") << std::endl;
        output << std::endl;
    }

    output << "final result: " << (result.pass ? "OK" : "NG") << std::endl;
}

/**
 * @brief 打印批量检测汇总信息到输出流
 * @param output 输出流
 * @param total_count 总图片数
 * @param ok_count OK 数量
 * @param ng_count NG 数量
 * @param error_count 错误数量
 */
static void print_batch_detect_summary(std::ostream &output,
                                       std::size_t total_count,
                                       int ok_count,
                                       int ng_count,
                                       int error_count)
{
    output << "batch detect completed" << std::endl;
    output << "total count:     " << total_count << std::endl;
    output << "ok count:      " << ok_count << std::endl;
    output << "ng count:      " << ng_count << std::endl;
    output << "error count:     " << error_count << std::endl;
}

/**
 * @brief 合并批量检测的整体返回码
 * @param overall_code 当前整体返回码
 * @param current_code 当前图片返回码
 * @return 合并后的返回码
 */
static int merge_detect_exit_code(int overall_code, int current_code)
{
    /* 如果任意一张图返回错误，则整体优先返回错误 */
    if (overall_code == VISION_EXIT_ERROR || current_code == VISION_EXIT_ERROR)
    {
        return VISION_EXIT_ERROR;
    }

    /* 如果没有错误但存在 NG，则整体返回 NG */
    if (overall_code == VISION_EXIT_NG || current_code == VISION_EXIT_NG)
    {
        return VISION_EXIT_NG;
    }

    return VISION_EXIT_OK;
}

/**
 * @brief 打印单条历史记录到输出流
 * @param output 输出流
 * @param record 检测记录
 * @param index 记录序号（0-based）
 */
static void print_record(std::ostream &output,
                         const inspection_record &record,
                         std::size_t index)
{
    output << "记录序号:     " << (index + 1) << std::endl;
    output << "检测时间:     " << record.inspected_at << std::endl;
    output << "产品编码:     " << record.product_code << std::endl;
    output << "检测结果:     " << (record.pass ? "OK" : "NG") << std::endl;
    output << "失败原因:     " << record.failure_reason << std::endl;
    output << "操作员:       " << record.operator_name << std::endl;
    output << "配方版本:     " << record.recipe_version << std::endl;
    output << "图片路径:     " << record.image_path << std::endl;
    output << std::endl;
}

/**
 * @brief 处理 detect 子命令：执行单图或目录批量检测
 * @param options detect 命令选项
 * @param output 标准输出流
 * @return VISION_EXIT_OK / VISION_EXIT_NG / VISION_EXIT_ERROR
 */
int handle_detect_command(const detect_command_options &options,
                          std::ostream &output)
{
    RecipeService recipe_service;
    HistoryService history_service;
    InspectionService inspection_service;
    recipe_load_result load_result{};
    detect_input_resolution resolution{};
    std::string error_message;
    int ok_count = 0;
    int ng_count = 0;
    int error_count = 0;
    int overall_code = VISION_EXIT_OK;
    std::size_t index = 0;

    /* 通过 RecipeService 加载配方 */
    load_result = recipe_service.load_recipe(options.recipe_path);
    if (!load_result.success)
    {
        LOG_PRINT_ERR("cli", "recipe load failed: %s\n", load_result.error_message.c_str());
        std::cerr << "[ERR] recipe load failed: " << load_result.error_message << std::endl;
        return VISION_EXIT_ERROR;
    }

    /* 解析输入路径（单图或目录） */
    if (!resolve_detect_input_paths(options.image_path, resolution, error_message))
    {
        LOG_PRINT_ERR("cli", "resolve detect input paths failed: %s\n", error_message.c_str());
        std::cerr << "[ERR] resolve detect input paths failed: " << error_message << std::endl;
        return VISION_EXIT_ERROR;
    }

    /* 通过 HistoryService 初始化数据库 */
    if (!history_service.initialize_repository(options.db_path).success)
    {
        LOG_PRINT_ERR("cli", "history service initialization failed: %s\n", options.db_path.c_str());
        std::cerr << "[ERR] history service initialization failed: " << options.db_path << std::endl;
        return VISION_EXIT_ERROR;
    }

    /* 遍历所有图片执行检测，如果是单图，就只遍历一次 */
    for (index = 0; index < resolution.image_paths.size(); ++index)
    {
        recipe_config recipe = load_result.recipe;
        cv::Rect roi(recipe.checkpoints[0].roi.x,
                     recipe.checkpoints[0].roi.y,
                     recipe.checkpoints[0].roi.width,
                     recipe.checkpoints[0].roi.height);
        double threshold = recipe.checkpoints[0].threshold;
        cv::Mat color;
        inspection_execution_result execution{};

        /* 如果提供了 ROI 或阈值覆盖参数，则应用覆盖 */
        if (options.has_roi_override || options.has_threshold_override)
        {
            if (options.has_roi_override)
            {
                roi = options.roi_override;
            }
            if (options.has_threshold_override)
            {
                threshold = options.threshold_override;
            }
            apply_override_to_first_checkpoint(recipe, roi, threshold);
        }

        /* 读取彩色图，persist_image 传给引擎后内部转灰度 */
        color = cv::imread(resolution.image_paths[index], cv::IMREAD_COLOR);
        if (color.empty())
        {
            LOG_PRINT_ERR("cli", "failed to read image: %s\n", resolution.image_paths[index].c_str());
            std::cerr << "[ERR] failed to read image: " << resolution.image_paths[index] << std::endl;
            ++error_count;
            overall_code = merge_detect_exit_code(overall_code, VISION_EXIT_ERROR);
            continue;
        }

        /* 通过 InspectionService 执行检测+持久化闭环（CLI 模式下班次和工单号为空） */
        execution = inspection_service.execute_once(options.db_path,
                                                    recipe,
                                                    color,
                                                    color,
                                                    options.operator_name,
                                                    "",    /* CLI 无班次输入 */
                                                    "");   /* CLI 无工单号输入 */

         /*如果检测失败*/
        if (execution.code != 0)
        {
            ++error_count;
            overall_code = merge_detect_exit_code(overall_code, VISION_EXIT_ERROR);
            continue;
        }

        /* 目录模式下只累计统计，不打印单条结果 */
        if (resolution.input_is_directory)
        {
            if (execution.result.pass)
            {
                ++ok_count;
            }
            else
            {
                ++ng_count;
            }
            overall_code = merge_detect_exit_code(overall_code,
                                                   execution.result.pass ? VISION_EXIT_OK : VISION_EXIT_NG);
            continue;
        }

        /* 单图模式：打印详细结果 */
        print_result(output, recipe, execution.result);

        /* 补充持久化状态输出，与原 run_detect_single_mode 行为一致 */
        if (!execution.saved_image_path.empty())
        {
            output << "detection image saved: " << execution.saved_image_path << std::endl;
        }
        else
        {
            output << "detection image not saved: current strategy does not meet save conditions" << std::endl;
        }

        if (execution.record_saved)
        {
            output << "detection record saved: " << options.db_path << std::endl;
        }

        return execution.result.pass ? VISION_EXIT_OK : VISION_EXIT_NG;
    }

    /* 打印批量检测汇总信息 */
    print_batch_detect_summary(output, resolution.image_paths.size(), ok_count, ng_count, error_count);
    return overall_code;
}

/**
 * @brief 处理 query 子命令：查询历史检测记录
 * @param options query 命令选项
 * @param output 标准输出流
 * @return VISION_EXIT_OK / VISION_EXIT_ERROR
 */
int handle_query_command(const query_command_options &options,
                         std::ostream &output)
{
    HistoryService history_service;
    history_query_result result{};
    std::size_t index = 0;

    /* 通过 HistoryService 查询历史记录 */
    result = history_service.query_history(options.db_path, options.query_condition);
    if (!result.success)
    {
        LOG_PRINT_ERR("cli", "history query failed: %s\n", result.error_message.c_str());
        return VISION_EXIT_ERROR;
    }

    /* 打印查询结果 */
    output << "query result count:     " << result.records.size() << std::endl;
    if (!result.records.empty())
    {
        output << std::endl;
        for (index = 0; index < result.records.size(); ++index)
        {
            print_record(output, result.records[index], index);
        }
    }

    return VISION_EXIT_OK;
}
