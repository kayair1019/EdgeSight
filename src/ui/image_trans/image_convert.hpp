/**
 * Qt 图像转换工具头文件
 *
 * 该文件负责声明 cv::Mat 到 QImage 的转换接口，
 * 以及检测结果标注纯函数 draw_inspection_overlay，
 * 供主窗口、ResultPage 和测试共同复用。
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/7/2
 * 项目已申请版权，请勿倒卖！
 */

#ifndef IMAGE_CONVERT_HPP
#define IMAGE_CONVERT_HPP

#include <QImage>                               /* Qt 图像类型 */
#include <opencv2/core.hpp>                     /* OpenCV cv::Mat 类型 */
#include <opencv2/imgproc.hpp>                  /* cv::rectangle */

#include "core/result.hpp"                      /* inspection_result */
#include "core/recipe_parse/recipe.hpp"         /* recipe_config */

/**
 * mat_to_qimage - 将 OpenCV Mat 转换为 QImage
 * @mat: 输入图像，支持 CV_8UC1 灰度或 CV_8UC3 BGR，
 *       其他类型会尝试先转 BGR 再转换
 * @return: 转换得到的 QImage；对 BGR 会自动 swap 到 RGB；
 *          返回值持有独立像素缓冲，避免 cv::Mat 释放后出现悬垂指针
 */
QImage mat_to_qimage(const cv::Mat &mat);

/**
 * @brief 在图像上绘制 NG 检测点的红框标注（纯函数，不依赖任何类成员）
 * @param image 原始 BGR 图像（会被 clone，不修改原图）
 * @param result 检测结果
 * @param recipe 配方（用于获取 ROI 区域）
 * @return 标注后的 BGR 图像；输入为空时返回空 Mat
 */
cv::Mat draw_inspection_overlay(const cv::Mat &image,
                                const inspection_result &result,
                                const recipe_config &recipe);

#endif /* IMAGE_CONVERT_HPP */
