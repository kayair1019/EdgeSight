/**
 * 图片保存与缓存清理模块接口定义。
 *
 * 该文件负责声明图片落盘与缓存清理接口，
 * 让主程序根据配方策略决定是否保存图片并返回路径，
 * 以及在磁盘不足时清理旧图片文件。
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/7/4
 * 项目已申请版权，请勿倒卖！
 */

#ifndef IMAGE_STORE_HPP
#define IMAGE_STORE_HPP

#include <string>

#include <opencv2/core.hpp>

#include "core/recipe_parse/recipe.hpp"
#include "core/result.hpp"

/**
 * save_image_if_needed - 按配方策略决定是否保存图片
 * @db_path: SQLite 数据库路径，用于 sampled 策略统计历史检测次数
 * @recipe:  当前检测配方
 * @result:  当前检测结果
 * @image:   待保存图像
 * @saved_image_path: 输出图片路径；不保存时返回空字符串
 * @return: 成功返回 0，失败返回 -1
 */
int save_image_if_needed(const std::string &db_path,
                         const recipe_config &recipe,
                         const inspection_result &result,
                         const cv::Mat &image,
                         std::string &saved_image_path);

/**
 * set_save_disabled - 设置是否禁止图片保存
 * @disabled: true=禁止保存，false=恢复保存
 * @return: 无
 */
void set_save_disabled(bool disabled);

/**
 * is_save_disabled - 查询图片保存是否被禁止
 * @return: true=已禁止
 */
bool is_save_disabled();

/* ---- 图片缓存清理（磁盘空间不足时由 HealthService 调用） ---- */

/**
 * cleanup_ok_images - 清理图片根目录下最旧日期目录中的全部 OK 图片
 * @root_dir: 图片根目录路径
 * @return: 成功删除的文件数量，-1 表示出错
 */
int cleanup_ok_images(const std::string &root_dir);

#endif // IMAGE_STORE_HPP