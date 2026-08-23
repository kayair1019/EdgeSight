/**
 * 检测工作线程对象头文件
 *
 * 该文件声明 InspectionWorker：通过 moveToThread 迁移到工作线程，
 * 收到 request_inspection 槽调用后执行检测+持久化闭环，
 * 并以 inspection_finished 信号回传结果，避免阻塞 UI 线程。
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/5/30
 * 项目已申请版权，请勿倒卖！
 */

#ifndef INSPECTION_WORKER_HPP
#define INSPECTION_WORKER_HPP

#include <QObject>                              /* QObject 基类 */
#include <QMetaType>                            /* Q_DECLARE_METATYPE 宏 */
#include <QString>                              /* QString 类型 */
#include <opencv2/core.hpp>                     /* cv::Mat 类型 */

#include "core/recipe_parse/recipe.hpp"                      /* recipe_config 结构体 */
#include "core/result.hpp"                      /* inspection_result 结构体 */
#include "application/inspection_service/inspection_service.hpp"   /* inspection_execution_result */

/* 声明 Qt 元对象系统的类型，供跨线程信号槽按值传递使用 */
Q_DECLARE_METATYPE(recipe_config)
Q_DECLARE_METATYPE(inspection_execution_result)
Q_DECLARE_METATYPE(cv::Mat)

/**
 * InspectionWorker - 检测工作线程对象
 *
 * 使用方式：
 *  1. 构造后调用 moveToThread(QThread*) 迁移到工作线程
 *  2. 启动线程
 *  3. 外部通过 invokeMethod / 信号槽调用 request_inspection
 *  4. 监听 inspection_finished 获取结果
 */
class InspectionWorker : public QObject
{
    Q_OBJECT

public:
    /* 构造函数 */
    InspectionWorker(QObject *parent = nullptr);
    ~InspectionWorker();

public slots:
    /**
     * @brief 提交检测任务：执行检测+图片保存+记录写入闭环
     * @param db_path 数据库路径
     * @param recipe 检测配方
     * @param gray 灰度图像（用于检测）
     * @param persist_image 持久化图像（用于保存）
     * @param operator_name 操作员名称
     * @param shift 班次，如 "day" / "night"
     * @param work_order 工单号，操作员手动输入
     */
    void request_inspection(const QString &db_path,
                            const recipe_config &recipe,
                            const cv::Mat &gray,
                            const cv::Mat &persist_image,
                            const QString &operator_name,
                            const QString &shift,
                            const QString &work_order);

signals:
    /* 检测完成信号：回传完整的执行结果，包含检测输出、图片路径和写库状态 */
    void inspection_finished(const inspection_execution_result &execution);

private:
    InspectionService inspection_service_;      /* 检测服务实例 */
};

#endif /* INSPECTION_WORKER_HPP */
