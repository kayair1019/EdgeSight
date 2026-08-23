/*
 * camera_preview_worker.cpp
 *
 * 实现 CameraPreviewWorker：在后台线程中调用 V4L2CameraProvider
 * 的打开/取帧/关闭方法，通过信号把结果回传给主窗口。
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/5/25
 * 项目已申请版权，请勿倒卖！
 */

#include "ui/preview_thread/camera_preview_worker.hpp"
#include "data/logger_sys/logger.hpp"
#include <unistd.h>                                 /* usleep */
/*
 * @brief 构造函数
 * @param camera V4L2CameraProvider 指针（由 worker 线程独占访问并在析构时释放）
 * @param parent 父对象指针
 */
CameraPreviewWorker::CameraPreviewWorker(V4L2CameraProvider *camera,
                                         QObject *parent)
    : QObject(parent),
      camera_(camera)
{
}

/*
 * @brief 析构函数，关闭并释放摄像头对象
 */
CameraPreviewWorker::~CameraPreviewWorker()
{
    /* 析构时关闭并释放摄像头对象，由 worker 线程负责清理 */
    if (camera_ != nullptr)
    {
        camera_->close_camera();
        delete camera_;
        camera_ = nullptr;
    }
}

/*
 * @brief 在后台线程中打开摄像头
 */
void CameraPreviewWorker::start_preview_session()
{
    /* 若摄像头指针为空，直接上报失败 */
    if (camera_ == nullptr)
    {
        LOG_PRINT_ERR("camera","camera pointer is null in start_preview_session\n");
        emit preview_session_started(false);
        return;
    }

    /* 在后台线程中打开摄像头，避免阻塞 UI */
    bool result = camera_->open_camera();

    LOG_PRINT_INFO("camera","camera open_camera() returned %d\n", result);
    emit preview_session_started(result);
}

/*
 * @brief 在后台线程中关闭摄像头
 */
void CameraPreviewWorker::stop_preview_session()
{
    /* 摄像头指针为空时直接返回 */
    if (camera_ == nullptr)
    {
        return;
    }

    /*关闭摄像头*/
    camera_->close_camera();
}

/*
 * @brief 在后台线程中抓取一帧预览图像
 */
void CameraPreviewWorker::grab_preview_frame()
{
    /* 摄像头指针为空时回传空图像 */
    if (camera_ == nullptr)
    {
        LOG_PRINT_ERR("camera","camera pointer is null in request_preview_frame\n");
        emit preview_frame_ready(false, cv::Mat());
        return;
    }

    cv::Mat frame;

    /* 取帧失败时回传空图像，由主窗口统一执行失败计数 */
    if (!camera_->read_frame(frame) || frame.empty())
    {
        LOG_PRINT_ERR("camera","failed to read frame from camera\n");
        emit preview_frame_ready(false, cv::Mat());
        return;
    }

    LOG_PRINT_INFO("camera","successfully read frame from camera: size=%dx%d\n", frame.cols, frame.rows);
    emit preview_frame_ready(true, frame);
}

/**
 * @brief 在后台线程中切换摄像头分辨率（关闭当前设备→按新分辨率重开）
 * @param width 目标宽度
 * @param height 目标高度
 */
void CameraPreviewWorker::set_resolution(int width, int height)
{
    /* 先关闭当前摄像头 */
    camera_->close_camera();

    usleep(200 * 1000); /* 等待 200 ms，让摄像头有反应时间，否则会造成打开失败的bug */

    /* 按新分辨率重新打开 */
    bool ok = camera_->open_camera(width, height);
    /* 发射专用信号，避免触发 on_preview_session_started 中的状态重置 */
    emit resolution_changed(ok);
}
