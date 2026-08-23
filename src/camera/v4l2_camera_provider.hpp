/*
 * v4l2_camera_provider.hpp
 *
 * 该文件声明 V4L2CameraProvider：通过 OpenCV VideoCapture 直接操作
 * V4L2 USB 摄像头，提供打开、关闭、取帧功能。
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/5/25
 * 项目已申请版权，请勿倒卖！
 */

#ifndef V4L2_CAMERA_PROVIDER_HPP
#define V4L2_CAMERA_PROVIDER_HPP

#include <opencv2/videoio.hpp>
#include <opencv2/core.hpp>

/**
 * V4L2CameraProvider - USB 摄像头数据源
 *
 * 直接持有 cv::VideoCapture，打开时优先申请 MJPG 160x120@30fps，若首帧预热失败则自动回退到 YUYV；
 * 读帧后通过 normalize_frame_to_bgr 统一归一化为 BGR，兼容后端已解码的 MJPG BGR 帧与原始 MJPG 单通道缓冲区。
 */
class V4L2CameraProvider
{
public:
    /**
     * @brief 构造函数
     * @param device_index V4L2 设备索引（0 对应 /dev/video0）
     */
    V4L2CameraProvider(int device_index = 0);

    /**
     * @brief 析构函数，确保设备被关闭
     */
    ~V4L2CameraProvider();

    /**
    * @brief 打开摄像头，优先申请 MJPG，失败时回退 YUYV，只有首帧可读才返回成功
     * @return true=成功，false=所有候选格式均失败
     */
    bool open_camera();

    /**
     * @brief 按指定分辨率打开摄像头
     * @param width 目标宽度
     * @param height 目标高度
     * @return true=成功，false=所有候选格式均失败
     */
    bool open_camera(int width, int height);

    /**
     * @brief 关闭摄像头并释放资源
     */
    void close_camera();

    /**
     * @brief 查询摄像头是否已打开
     * @return true=已打开，false=已关闭
     */
    bool is_camera_open() const;

    /**
     * @brief 从摄像头读取一帧 BGR 图像
     * @param frame 输出 BGR 图像（CV_8UC3）
     * @return true=成功，false=读帧失败或设备未打开
     */
    bool read_frame(cv::Mat &frame);

private:
    /**
     * @brief 按指定 FOURCC 和分辨率打开并配置摄像头设备
     * @param requested_fourcc 申请的像素格式 FOURCC（如 YUYV 或 MJPG）
     * @param width 目标宽度
     * @param height 目标高度
     * @return true=设备成功打开，false=打开失败
     */
    bool configure_capture(int requested_fourcc, int width, int height);

    /**
     * @brief 读取驱动实际协商的 FOURCC，存入 negotiated_fourcc_
     * @return true=FOURCC 有效，false=驱动返回了无效 FOURCC
     */
    bool cache_negotiated_fourcc();

    /**
     * @brief 尝试连续读取最多 3 帧预热，成功读出可解码帧则返回 true
     * @return true=首帧可读，false=3 次均失败
     */
    bool warmup_capture();

    /**
     * @brief 将底层返回的原始帧统一转换为 BGR 三通道
     * @param raw_frame VideoCapture 返回的原始图像
     * @param frame 输出 BGR 图像
     * @param negotiated_fourcc 驱动实际协商的 FOURCC，用于区分 MJPG 单通道
     * @return true=转换成功，false=格式不支持或转换失败
     */
    static bool normalize_frame_to_bgr(const cv::Mat &raw_frame,
                                       cv::Mat &frame,
                                       int negotiated_fourcc);

    int              device_index_;      /* 摄像头设备索引 */
    int              negotiated_fourcc_; /* 驱动实际协商的 FOURCC */
    cv::VideoCapture capture_;           /* OpenCV 视频采集对象 */
};

#endif /* V4L2_CAMERA_PROVIDER_HPP */
