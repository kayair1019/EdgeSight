/*
 * camera_preview_worker.hpp
 *
 * 该文件声明 CameraPreviewWorker：在独立 QThread 中调用
 * V4L2CameraProvider 的取帧方法，通过信号把结果回传给主窗口，
 * 避免阻塞 UI 线程。
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/5/25
 * 项目已申请版权，请勿倒卖！
 */

#ifndef CAMERA_PREVIEW_WORKER_HPP
#define CAMERA_PREVIEW_WORKER_HPP

#include <QObject>
#include <opencv2/core.hpp>

#include "camera/v4l2_camera_provider.hpp"

/**
 * CameraPreviewWorker - 后台取帧对象
 *
 * 主窗口把该对象 moveToThread 到独立线程后，
 * 通过信号请求打开摄像头、取帧、关闭摄像头；
 * worker 在后台线程执行实际 V4L2 操作并通过信号回传结果。
 */
class CameraPreviewWorker : public QObject
{
    Q_OBJECT

public:
    /**
     * @brief 构造函数
     * @param camera V4L2CameraProvider 指针（在 setup_preview_worker() 后移交给 worker 线程独占访问与释放）
     * @param parent 父对象
     */
    CameraPreviewWorker(V4L2CameraProvider *camera, QObject *parent = nullptr);

    /**
     * @brief 析构函数
     */
    ~CameraPreviewWorker();

public slots:
    /**
     * @brief 在后台线程中打开摄像头
     */
    void start_preview_session();

    /**
     * @brief 在后台线程中关闭摄像头
     */
    void stop_preview_session();

    /**
     * @brief 在后台线程中抓取一帧预览图像
     */
    void grab_preview_frame();

    /**
     * @brief 在后台线程中切换摄像头分辨率（关闭→重开）
     * @param width 目标宽度
     * @param height 目标高度
     */
    void set_resolution(int width, int height);

signals:
    /**
     * @brief 摄像头打开完成信号
     * @param success true=打开成功，false=失败
     */
    void preview_session_started(bool success);

    /**
     * @brief 取帧完成信号
     * @param success true=取帧成功，false=失败
     * @param frame BGR 图像（成功时有效，失败时为空）
     */
    void preview_frame_ready(bool success, const cv::Mat &frame);

    /**
     * @brief 分辨率切换完成信号
     * @param success true=切换成功，false=切换失败
     */
    void resolution_changed(bool success);

private:
    V4L2CameraProvider *camera_; /* 摄像头对象指针，由 worker 独占访问并在析构时释放 */
};

#endif /* CAMERA_PREVIEW_WORKER_HPP */
