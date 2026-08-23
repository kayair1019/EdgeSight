/*
 * 健康处置服务实现文件
 *
 * 该文件实现磁盘不足自动处置逻辑：
 * - 委托 data 层清理最旧日期目录下的 OK 图片
 * - 控制 image_store 的保存开关
 * - 记录处置日志
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/6/28
 * 项目已申请版权，请勿倒卖！
 */

#include "application/health_service/health_service.hpp"

#include <string>

#include "data/image_sys/image_store.hpp"
#include "data/logger_sys/logger.hpp"

/* ---- 构造 ---- */

HealthService::HealthService(const std::string &image_root_dir)
    : QObject(nullptr)
    , image_root_dir_(image_root_dir)
{
}

/* ---- 公共槽 ---- */

/**
 * @brief 接收磁盘状态变化，按阈值分档处置
 */
void HealthService::on_disk_status_changed(const QString &disk_status,
                                           int disk_usage_percent)
{
    if (disk_status == "ERR")
    {
        LOG_PRINT_ERR("HEALTH_SVC",
                      "Disk critical (%d%%), cleaning images and stopping save",
                      disk_usage_percent);

        /* 先尝试清理释放空间 */
        int cleaned = cleanup_old_ok_images();
        LOG_PRINT_ERR("HEALTH_SVC",
                      "Cleaned %d files, now stopping image save", cleaned);

        /* 再禁止保存 */
        stop_image_save();
    }
    else if (disk_status == "WARN")
    {
        LOG_PRINT_WARN("HEALTH_SVC",
                       "Disk usage high (%d%%), cleaning oldest OK images",
                       disk_usage_percent);

        cleanup_old_ok_images();
    }
    else if (disk_status == "OK")
    {
        /* 磁盘恢复正常，重新开启图片保存 */
        if (is_save_disabled())
        {
            LOG_PRINT_INFO("HEALTH_SVC",
                           "Disk recovered (%d%%), resuming image save",
                           disk_usage_percent);
            resume_image_save();
        }
    }
    /* UNKNOWN 状态不做任何处置 */
}

/* ---- 私有方法 ---- */

/**
 * @brief 清理图片根目录下最旧日期目录中所有 OK 图片
 *
 * 调用 data 层 image_store::cleanup_ok_images 执行底层文件操作，
 * 本层仅负责结果日志记录。
 *
 * @return 成功删除的文件数量，-1 表示出错
 */
int HealthService::cleanup_old_ok_images()
{
    /* 委托 data 层执行底层文件操作 */
    int deleted = cleanup_ok_images(image_root_dir_);

    /* 根据结果记录日志 */
    if (deleted < 0)
    {
        LOG_PRINT_ERR("HEALTH_SVC", "Failed to cleanup OK images");
    }
    else if (deleted == 0)
    {
        LOG_PRINT_INFO("HEALTH_SVC", "No OK images to clean");
    }
    else
    {
        LOG_PRINT_INFO("HEALTH_SVC", "Cleaned %d OK image files", deleted);
    }

    return deleted;
}

/**
 * @brief 禁止图片保存并记录风险日志
 */
void HealthService::stop_image_save()
{
    set_save_disabled(true);
    LOG_PRINT_ERR("HEALTH_SVC",
                  "RISK: Image saving DISABLED due to critical disk space");
}

/**
 * @brief 恢复图片保存
 */
void HealthService::resume_image_save()
{
    set_save_disabled(false);
    LOG_PRINT_INFO("HEALTH_SVC", "Image saving RESUMED after disk recovery");
}
