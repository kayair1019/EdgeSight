/*
 * inspection_service.cpp - 检测服务实现文件
 *
 * 该文件实现 InspectionService::execute_once，
 * 串联检测、图片保存、记录写入和写库失败回收逻辑。
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/6/22
 * 项目已申请版权，请勿倒卖！
 */

#include "application/inspection_service/inspection_service.hpp"   /* 本模块接口 */

#include <cstdio>                               /* std::remove */
#include <ctime>                                /* std::time, localtime_r */
#include <unistd.h>                             /* rmdir */

#include "core/inspection_core/inspection_engine.hpp"           /* run_inspection */
#include "data/image_sys/image_store.hpp"                 /* save_image_if_needed */
#include "data/database_sys/record_repository.hpp"           /* save_record */
#include "data/logger_sys/logger.hpp"                      /* LOG_PRINT_ERR */

/**
 * @brief 生成当前本地时间字符串
 * @return 格式为 "YYYY-MM-DD HH:MM:SS" 的时间字符串
 */
static std::string build_current_timestamp()
{
    std::time_t current_time = std::time(nullptr);
    std::tm local_time{};
    char time_buffer[32] = {0};

    localtime_r(&current_time, &local_time);
    if (std::strftime(time_buffer, sizeof(time_buffer), "%Y-%m-%d %H:%M:%S", &local_time) == 0)
    {
        return "unknown-time";
    }

    return time_buffer;
}

/**
 * @brief 从检测结果中提取第一条失败原因
 * @param result 检测结果
 * @return 第一条 NG 检测点名称，全部通过时返回空字符串
 */
static std::string build_failure_reason(const inspection_result &result)
{
    std::size_t index = 0;

    for (index = 0; index < result.items.size(); ++index)
    {
        if (!result.items[index].pass)
        {
            return result.items[index].name;
        }
    }

    return "";
}

/**
 * @brief 写库失败时回收已保存的图片文件及其空父目录
 * @param saved_image_path 已保存的图片路径
 * @return 无
 */
static void cleanup_saved_image_path(const std::string &saved_image_path)
{
    std::size_t pos = std::string::npos;

    if (saved_image_path.empty())
    {
        return;
    }

    /* 先删除图片文件本身 */
    std::remove(saved_image_path.c_str());

    /* 逐层向上尝试删除空父目录（最多 4 层），避免残留空目录层级 */
    pos = saved_image_path.find_last_of('/');
    if (pos != std::string::npos)
    {
        rmdir(saved_image_path.substr(0, pos).c_str());
    }

    pos = (pos != std::string::npos) ? saved_image_path.substr(0, pos).find_last_of('/') : std::string::npos;
    if (pos != std::string::npos)
    {
        rmdir(saved_image_path.substr(0, pos).c_str());
    }

    pos = (pos != std::string::npos) ? saved_image_path.substr(0, pos).find_last_of('/') : std::string::npos;
    if (pos != std::string::npos)
    {
        rmdir(saved_image_path.substr(0, pos).c_str());
    }

    pos = (pos != std::string::npos) ? saved_image_path.substr(0, pos).find_last_of('/') : std::string::npos;
    if (pos != std::string::npos)
    {
        rmdir(saved_image_path.substr(0, pos).c_str());
    }
}

/**
 * @brief 执行一次完整的检测+持久化闭环
 * @param db_path SQLite 数据库文件路径
 * @param recipe 检测配方
 * @param inspection_image 灰度图像（保留兼容性，引擎内部使用 persist_image 自适应 channels）
 * @param persist_image 用于保存的图片
 * @param operator_name 操作员名称
 * @param shift 班次，如 "day" / "night"
 * @param work_order 工单号，操作员手动输入
 * @return 执行结果
 */
inspection_execution_result InspectionService::execute_once(const std::string &db_path,
                                                            const recipe_config &recipe,
                                                            const cv::Mat &inspection_image,
                                                            const cv::Mat &persist_image,
                                                            const std::string &operator_name,
                                                            const std::string &shift,
                                                            const std::string &work_order) const
{
    inspection_execution_result execution{};
    inspection_record record{};

    /* 传 persist_image（BGR）给引擎，引擎内部自适应灰度/彩色 */
    execution.code = run_inspection(recipe, persist_image, execution.result);
    if (execution.code != 0)
    {
        execution.error_message = "inspection failed";
        LOG_PRINT_ERR("application", "inspection failed\n");
        return execution;
    }

    /* 按配方策略决定是否保存图片 */
    if (save_image_if_needed(db_path, recipe, execution.result, persist_image, execution.saved_image_path) != 0)
    {
        execution.code = 1;
        execution.error_message = "save image failed";
        LOG_PRINT_ERR("application", "save image failed\n");
        return execution;
    }

    /* 构造检测记录 */
    record.inspected_at = build_current_timestamp();
    record.product_code = recipe.product_code;
    record.pass = execution.result.pass;
    record.failure_reason = build_failure_reason(execution.result);
    record.operator_name = operator_name.empty() ? "unknown" : operator_name;
    record.recipe_version = recipe.recipe_version;
    record.image_path = execution.saved_image_path;
    record.shift = shift.empty() ? "day" : shift;           /* 班次默认 day */
    record.work_order = work_order;                          /* 工单号可为空字符串 */

    /* 写入数据库，失败时回收已保存图片 */
    execution.record_saved = save_record(db_path, record) == 0;/*save_record函数返回值与0相等表示成功*/
    if (!execution.record_saved)
    {
        cleanup_saved_image_path(execution.saved_image_path);
        execution.saved_image_path.clear();
        execution.code = 1;
        execution.error_message = "save record failed";
    }

    return execution;
}
