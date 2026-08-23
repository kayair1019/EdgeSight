/*
 * 健康处置服务头文件
 *
 * 该文件声明 HealthService 类，作为系统层 HealthMonitor 与
 * 数据层 image_store 之间的应用层协调者，负责：
 * - 磁盘 WARN 时清理最旧日期目录下的 OK 图片
 * - 磁盘 ERR 时停止图片保存并记录风险日志
 * - 磁盘恢复 OK 时重新开启图片保存
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/6/28
 * 项目已申请版权，请勿倒卖！
 */

#ifndef HEALTH_SERVICE_HPP
#define HEALTH_SERVICE_HPP

#include <QObject>
#include <QString>
#include <string>

/**
 * HealthService - 健康处置服务
 *
 * 接收 HealthMonitor 发来的磁盘状态变化信号，
 * 根据状态执行清理或禁止保存动作。
 * 对象应迁移到与 HealthMonitor 相同的健康巡检线程中运行。
 */
class HealthService : public QObject
{
    Q_OBJECT

public:
    /**
     * @brief 构造健康处置服务
     * @param image_root_dir 图片保存根目录（来自配方 imageSave.rootDir）
     */
    HealthService(const std::string &image_root_dir);

public slots:
    /**
     * @brief 接收磁盘状态变化，执行对应处置
     * @param disk_status 磁盘状态（"OK"/"WARN"/"ERR"/"UNKNOWN"）
     * @param disk_usage_percent 使用率百分比
     */
    void on_disk_status_changed(const QString &disk_status, int disk_usage_percent);

private:
    /**
     * @brief 清理图片根目录下最旧日期目录中的全部 OK 图片
     * @return 成功删除的文件数量，-1 表示出错
     */
    int cleanup_old_ok_images();

    /**
     * @brief 禁止图片保存并记录风险日志
     */
    void stop_image_save();

    /**
     * @brief 恢复图片保存
     */
    void resume_image_save();

    std::string image_root_dir_;  /* 图片保存根目录 */
};

#endif /* HEALTH_SERVICE_HPP */
