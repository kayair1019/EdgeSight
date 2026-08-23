/**
 * 检测工作线程对象实现文件
 *
 * 该文件把检测+持久化闭环包装成 Qt 槽，方便在工作线程中执行，
 * 避免阻塞 UI 线程。构造时通过 qRegisterMetaType 注册所需元类型，
 * 使得信号槽跨线程传递时 Qt 能正确拷贝参数。
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/6/22
 * 项目已申请版权，请勿倒卖！
 */

#include "ui/inspection_thread/inspection_worker.hpp"             /* 本模块接口 */

/**
 * @brief InspectionWorker 构造函数：注册 Qt 元类型
 * @param parent 父对象指针，用于对象 lifetime 管理
 */
InspectionWorker::InspectionWorker(QObject *parent) : QObject(parent)
{
    /* 必须带显式名称注册，旧式 SIGNAL/SLOT 宏 normalize 后按字面量查找；
     * 不可改用 qRegisterMetaType<cv::Mat>()（无参版），否则名称不匹配导致跨线程传参静默失败
     */
    qRegisterMetaType<recipe_config>("recipe_config");
    qRegisterMetaType<inspection_execution_result>("inspection_execution_result");
  
}

/**
 * @brief InspectionWorker 析构函数：无额外资源需要释放
 */
InspectionWorker::~InspectionWorker()
{
}

/**
 * @brief 执行一次检测+持久化闭环并通过信号回传结果
 * @param db_path 数据库路径
 * @param recipe 检测配方
 * @param gray 灰度图像（保留兼容性，检测引擎内部使用 persist_image 自适应 channels）
 * @param persist_image 持久化图像（用于保存）
 * @param operator_name 操作员名称
 * @param shift 班次，如 "day" / "night"
 * @param work_order 工单号，操作员手动输入
 */
void InspectionWorker::request_inspection(const QString &db_path,
                                          const recipe_config &recipe,
                                          const cv::Mat &gray,
                                          const cv::Mat &persist_image,
                                          const QString &operator_name,
                                          const QString &shift,
                                          const QString &work_order)
{
    /* 调用 InspectionService 完成检测+图片保存+记录写入 */
    inspection_execution_result execution = inspection_service_.execute_once(
        db_path.toStdString(), recipe, gray, persist_image,
        operator_name.toStdString(),
        shift.toStdString(),
        work_order.toStdString());

    /* 无论成功失败都发射信号，让 UI 侧统一处理 */
    emit inspection_finished(execution);
}
