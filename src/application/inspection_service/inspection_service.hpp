/*
 * inspection_service.hpp - 检测服务头文件
 *
 * 该文件声明 InspectionService：包装 run_inspection()、
 * save_image_if_needed()、save_record() 和写库失败回收逻辑，
 * 使上层调用者通过一次调用即可完成检测+持久化闭环。
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/5/30
 * 项目已申请版权，请勿倒卖！
 */

#ifndef INSPECTION_SERVICE_HPP
#define INSPECTION_SERVICE_HPP

#include <string>

#include <opencv2/core.hpp>

#include "core/recipe_parse/recipe.hpp"
#include "core/result.hpp"

/* 单次检测执行的完整结果，包含检测输出、图片路径和写库状态 */
typedef struct {
    int code;                           /* 0=成功，非0=失败 */
    inspection_result result;           /* 检测结果 */
    bool record_saved;                  /* 记录是否成功写入数据库 */
    std::string saved_image_path;       /* 已保存的图片路径，空表示未保存 */
    std::string error_message;          /* 失败时的错误信息 */
} inspection_execution_result;

/**
 * InspectionService - 检测服务
 *
 * 将检测、图片保存、记录写入和失败收口封装为一次调用，
 * 让 GUI 和 CLI 无需分别调用底层接口。
 */
class InspectionService
{
public:
    /**
     * @brief 执行一次完整的检测+持久化闭环
     * @param db_path SQLite 数据库文件路径
     * @param recipe 检测配方
     * @param inspection_image 用于检测的灰度图像
     * @param persist_image 用于保存的图片（可为原图或 BGR 版本）
     * @param operator_name 操作员名称
     * @param shift 班次，如 "day" / "night"
     * @param work_order 工单号，操作员手动输入
     * @return 执行结果，包含检测输出、图片路径和写库状态
     */
    inspection_execution_result execute_once(const std::string &db_path,
                                            const recipe_config &recipe,
                                            const cv::Mat &inspection_image,
                                            const cv::Mat &persist_image,
                                            const std::string &operator_name,
                                            const std::string &shift,
                                            const std::string &work_order) const;
};

#endif /* INSPECTION_SERVICE_HPP */
