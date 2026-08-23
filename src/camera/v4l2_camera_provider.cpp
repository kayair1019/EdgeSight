/*
 * v4l2_camera_provider.cpp
 *
 * 实现 V4L2CameraProvider：直接操作 cv::VideoCapture，
 * 按当前设备上已验证可完整出帧的配置申请相机，并在读帧后统一归一化为 BGR。
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/5/25
 * 项目已申请版权，请勿倒卖！
 */

#include "camera/v4l2_camera_provider.hpp"

#include <cstdlib>

#include <opencv2/imgproc.hpp>
#include <opencv2/imgcodecs.hpp>

#include "data/logger_sys/logger.hpp"

/*未命名空间，限制下述函数和变量仅能在本文件使用，类似于static */
namespace
{
#if 0   /*设置摄像头分辨率*/
    const int CAMERA_FRAME_WIDTH = 1280;
    const int CAMERA_FRAME_HEIGHT = 720;
#else
    const int CAMERA_FRAME_WIDTH = 640;
    const int CAMERA_FRAME_HEIGHT = 480;
#endif
        /*设置摄像头帧率*/
    const int CAMERA_FRAME_FPS = 30;

/*
 * @brief 判断 FOURCC 是否为 MJPG
 * @param fourcc 待判断的 FOURCC 编码
 * @return true=是 MJPG，false=不是 MJPG
 */
bool is_mjpg_fourcc(int fourcc)
{
    return fourcc == cv::VideoWriter::fourcc('M', 'J', 'P', 'G');
}

/*
 * @brief 判断 FOURCC 是否为 YUYV
 * @param fourcc 待判断的 FOURCC 编码
 * @return true=是 YUYV，false=不是 YUYV
 */
bool is_yuyv_fourcc(int fourcc)
{
    return fourcc == cv::VideoWriter::fourcc('Y', 'U', 'Y', 'V');
}

/*
 * @brief 判断 MJPG 原始缓冲区是否包含完整 JPEG 头尾标记
 * @param raw_frame V4L2 返回的单通道压缩缓冲区
 * @return true=头尾标记完整，false=缓冲区明显截断
 */
bool has_complete_jpeg_markers(const cv::Mat &raw_frame)
{
    /* 非单通道或空缓冲区直接判为无效 JPEG */
    if (raw_frame.empty() || raw_frame.type() != CV_8UC1)
    {
        return false;
    }

    /*raw_frame.total代表总的原始帧数量，raw_frame.elemSize()代表每个元素的字节数
    *此处表示计算缓冲区长度，并转换为int类型(static_cast<int>)，以便后续访问最后两个字节进行 JPEG 头尾标记验证
    */
    const int total_bytes = static_cast<int>(raw_frame.total() * raw_frame.elemSize());

    /* JPEG 至少要有 SOI/EOI 两组标记 */
    if (total_bytes < 4)
    {
        return false;
    }

    const unsigned char *buffer = raw_frame.ptr<unsigned char>(0);
    return buffer[0] == 0xFF
        && buffer[1] == 0xD8
        && buffer[total_bytes - 2] == 0xFF
        && buffer[total_bytes - 1] == 0xD9;
}
}

/*
 * @brief 构造函数
 * @param device_index V4L2 设备索引（0 对应 /dev/video0）
 */
V4L2CameraProvider::V4L2CameraProvider(int device_index)
    : device_index_(device_index),
      negotiated_fourcc_(0)
{
}

/*
 * @brief 析构函数，确保设备被关闭
 */
V4L2CameraProvider::~V4L2CameraProvider()
{
    close_camera();
}

/*
 * @brief 按指定 FOURCC 和分辨率打开并配置摄像头设备
 * @param requested_fourcc 申请的像素格式 FOURCC（如 YUYV 或 MJPG）
 * @param width 目标宽度
 * @param height 目标高度
 * @return true=设备成功打开，false=打开失败
 */
bool V4L2CameraProvider::configure_capture(int requested_fourcc, int width, int height)
{
    /* 必须强制覆盖，确保 V4L2 超时参数不被 shell 环境变量干扰 */
    setenv("OPENCV_V4L_BUFFERS", "3", 1);
    setenv("OPENCV_VIDEOIO_V4L_SELECT_TIMEOUT", "2", 1);

    /* 指定 V4L2 后端打开设备 */
    //capture_.open(device_index_, cv::CAP_V4L2);
    capture_.open(device_index_);

    /* 打开失败直接返回 */
    if (!capture_.isOpened())
    {
        LOG_PRINT_ERR("camera","failed to open camera device\n");
        return false;
    }

    /* 设置分辨率和帧率、格式，用参数替代编译期常量 */
    capture_.set(cv::CAP_PROP_FRAME_WIDTH, static_cast<double>(width));
    capture_.set(cv::CAP_PROP_FRAME_HEIGHT, static_cast<double>(height));
    capture_.set(cv::CAP_PROP_FPS, static_cast<double>(CAMERA_FRAME_FPS));
    capture_.set(cv::CAP_PROP_FOURCC, static_cast<double>(requested_fourcc));

    /* YUYV 保留原始双通道，MJPG 交给后端优先解码，避免当前后端在 MJPG 原始模式下卡住 */
    if (is_yuyv_fourcc(requested_fourcc))
    {
        capture_.set(cv::CAP_PROP_CONVERT_RGB, 0.0);
    }
    else if (is_mjpg_fourcc(requested_fourcc))
    {
        /*表示让opencv将MJPG解码为BGR格式，1代表启用，0代表禁用*/
        capture_.set(cv::CAP_PROP_CONVERT_RGB, 1.0);
    }
    else
    {
        capture_.set(cv::CAP_PROP_CONVERT_RGB, 1.0);
    }

    return true;
}

/*
 * @brief 读取驱动实际协商的 FOURCC，存入 negotiated_fourcc_
 * @return true=FOURCC 有效，false=驱动返回了无效 FOURCC
 */
bool V4L2CameraProvider::cache_negotiated_fourcc()
{
    /* 读回驱动实际协商的 FOURCC，供 read_frame 中解码分支使用 */
    negotiated_fourcc_ = static_cast<int>(capture_.get(cv::CAP_PROP_FOURCC));

    /* FOURCC 为 0 说明驱动未返回有效格式 */
    if (negotiated_fourcc_ == 0)
    {
        LOG_PRINT_ERR("camera","driver returned zero FOURCC after open\n");
        return false;
    }

    return true;
}

/*
 * @brief 尝试连续读取最多 3 帧预热，成功读出可解码帧则返回 true
 * @return true=首帧可读，false=3 次均失败
 */
bool V4L2CameraProvider::warmup_capture()
{
    /* 最多尝试 3 次读取首帧，任意一次成功即视为摄像头就绪 */
    for (int attempt = 0; attempt < 3; ++attempt)
    {
        cv::Mat raw_frame;
        cv::Mat frame;

        /* 用 read() 取首帧，保持与当前 V4L2 后端更稳定的调用路径一致 */
        if (!capture_.read(raw_frame))
        {
            LOG_PRINT_ERR("camera","warmup read failed on attempt %d\n", attempt + 1);
            continue;
        }

        /* 尝试归一化为 BGR，确认解码路径畅通 */
        if (!normalize_frame_to_bgr(raw_frame, frame, negotiated_fourcc_))
        {
            LOG_PRINT_ERR("camera","warmup normalize failed on attempt %d\n", attempt + 1);
            continue;
        }

        /* 首帧成功，摄像头就绪 */
        return true;
    }

    /* 3 次均失败，拒绝打开 */
    LOG_PRINT_ERR("camera","warmup failed after 3 attempts, rejecting camera open\n");
    return false;
}

/*
 * @brief 将底层返回的原始帧统一转换为 BGR 三通道
 * @param raw_frame VideoCapture 返回的原始图像
 * @param frame 输出 BGR 图像
 * @param negotiated_fourcc 驱动协商的 FOURCC 码（用于 MJPG 判断）
 * @return true=转换成功，false=格式不支持或转换失败
 */
bool V4L2CameraProvider::normalize_frame_to_bgr(const cv::Mat &raw_frame,
                                                cv::Mat &frame,
                                                int negotiated_fourcc)
{
    /* 过滤无效帧，避免后续颜色转换触发 OpenCV 断言 */
    if (raw_frame.empty() || raw_frame.data == nullptr
        || raw_frame.cols <= 0 || raw_frame.rows <= 0)
    {
        frame.release();
        LOG_PRINT_ERR("camera","invalid raw frame from camera device\n");
        return false;
    }

    try
    {
        /* MJPG 模式优先兼容两种返回：后端已解码 BGR，或原始 JPEG 单通道缓冲区 */
        if (is_mjpg_fourcc(negotiated_fourcc))
        {
            /* 后端若已经解码成 BGR，则直接接受，避免重复解码 */
            if (raw_frame.type() == CV_8UC3)
            {
                frame = raw_frame.clone();
            }
            /* 原始单通道缓冲区按 JPEG 压缩流处理 */
            else if (raw_frame.type() == CV_8UC1)
            {
                /* 仅接受头尾标记完整的 JPEG，截断帧一律丢弃 */
                if (!has_complete_jpeg_markers(raw_frame))
                {
                    frame.release();
                    LOG_PRINT_ERR("camera","truncated MJPG frame from camera device\n");
                    return false;
                }

                /* 将 1xN 的单通道缓冲区解码为 BGR 图像 */
                cv::Mat decoded = cv::imdecode(raw_frame.reshape(1, 1), cv::IMREAD_COLOR);
                if (decoded.empty())
                {
                    frame.release();
                    LOG_PRINT_ERR("camera","failed to decode MJPG frame from camera device\n");
                    return false;
                }
                frame = decoded;
            }
            else
            {
                frame.release();
                LOG_PRINT_ERR("camera","unsupported MJPG frame type from camera device\n");
                return false;
            }
        }
        /* 已经是 BGR 三通道则直接 clone */
        else if (raw_frame.type() == CV_8UC3)
        {
            /*clone代表拷贝*/
            frame = raw_frame.clone();
        }
        /* 非 MJPG 的单通道帧按灰度处理，转换为 BGR */
        else if (raw_frame.type() == CV_8UC1)
        {
            cv::cvtColor(raw_frame, frame, cv::COLOR_GRAY2BGR);
        }
        /* 某些 UVC 设备会返回 BGRA，需去掉 alpha 通道 */
        else if (raw_frame.type() == CV_8UC4)
        {
            cv::cvtColor(raw_frame, frame, cv::COLOR_BGRA2BGR);
        }
        /* 某些设备在 YUYV 模式下仍返回双通道 YUV422，需要手动转 BGR */
        else if (raw_frame.type() == CV_8UC2)
        {
            try
            {
                cv::cvtColor(raw_frame, frame, cv::COLOR_YUV2BGR_YUY2);
            }
            catch (const cv::Exception &)
            {
                /* 部分驱动返回 UYVY 字节序而非 YUYV，回退到 UYVY 转换 */
                cv::cvtColor(raw_frame, frame, cv::COLOR_YUV2BGR_UYVY);
            }
        }
        else
        {
            frame.release();
            LOG_PRINT_ERR("camera","unsupported raw frame type from camera device \n");
            return false;
        }
    }
    catch (const cv::Exception &)
    {
        frame.release();
        LOG_PRINT_ERR("camera","OpenCV exception while converting frame from camera device \n");
        return false;
    }

    /* 统一保证对外返回独立的 BGR 三通道图像 */
    if (frame.empty() || frame.type() != CV_8UC3)
    {
        frame.release();
        LOG_PRINT_ERR("camera","failed to normalize frame to BGR from camera device \n");
        return false;
    }

    frame = frame.clone();
    return true;
}


/*
 * @brief 打开摄像头（默认 640x480），委托到带参版本
 * @return true=成功，false=所有候选格式均失败
 */
bool V4L2CameraProvider::open_camera()
{
    return open_camera(CAMERA_FRAME_WIDTH, CAMERA_FRAME_HEIGHT);
}

/*
 * @brief 按指定分辨率打开摄像头，优先 MJPG，失败时回退 YUYV
 * @param width 目标宽度
 * @param height 目标高度
 * @return true=成功，false=所有候选格式均失败
 */
bool V4L2CameraProvider::open_camera(int width, int height)
{
    const int yuyv_fourcc = cv::VideoWriter::fourcc('Y', 'U', 'Y', 'V');
    const int mjpg_fourcc = cv::VideoWriter::fourcc('M', 'J', 'P', 'G');
    const int candidate_fourccs[2] = {mjpg_fourcc, yuyv_fourcc};

    try
    {
        /* 依次用 MJPG、YUYV 尝试打开摄像头，只有首帧可读时才视为成功 */
        for (int index = 0; index < 2; ++index)
        {
            /* 每次重试前先关闭上次打开的设备 */
            close_camera();

            /* 按当前候选 FOURCC 和指定分辨率打开并配置设备 */
            if (!configure_capture(candidate_fourccs[index], width, height))
            {
                continue;
            }

            /* 读取驱动实际协商的 FOURCC */
            if (!cache_negotiated_fourcc())
            {
                close_camera();
                continue;
            }

            /* 预热：确认首帧可读，避免假成功 */
            if (warmup_capture())
            {
                return true;
            }

            /* 预热失败，关闭设备并尝试下一个 FOURCC */
            close_camera();
        }
    }
    catch (const cv::Exception &)
    {
        /* OpenCV 异常统一收敛为打开失败，使用 close_camera 统一清理 */
        close_camera();
        LOG_PRINT_ERR("camera","OpenCV exception while opening camera device \n");
    }

    /* 所有候选格式均失败 */
    negotiated_fourcc_ = 0;
    LOG_PRINT_ERR("camera","failed to open camera device with any candidate format\n");
    return false;
}

/*
 * @brief 关闭摄像头并释放资源
 */
void V4L2CameraProvider::close_camera()
{
    /* 仅在已打开时释放，避免重复 release */
    if (capture_.isOpened())
    {
        capture_.release();
    }

    /* 清零协商格式缓存 */
    negotiated_fourcc_ = 0;
}

/*
 * @brief 查询摄像头是否已打开
 * @return true=已打开，false=已关闭
 */
bool V4L2CameraProvider::is_camera_open() const
{
    return capture_.isOpened();
}

/*
 * @brief 从摄像头读取一帧 BGR 图像
 * @param frame 输出 BGR 图像（CV_8UC3）
 * @return true=成功，false=读帧失败或设备未打开
 */
bool V4L2CameraProvider::read_frame(cv::Mat &frame)
{
    /* 未打开时拒绝取帧 */
    if (!capture_.isOpened())
    {
        LOG_PRINT_ERR("camera","attempted to read frame but camera device is not open\n");
        return false;
    }

    try
    {
        cv::Mat raw_frame;

        /* 用 read() 取帧，避免在当前后端上引入额外的 V4L2 缓冲队列异常 */
        if (!capture_.read(raw_frame))
        {
            LOG_PRINT_ERR("camera","failed to read frame from camera device \n");
            return false;
        }

        /* 将原始帧归一化为 BGR，传入协商的 FOURCC 用于 MJPG 判断 */
        return normalize_frame_to_bgr(raw_frame, frame, negotiated_fourcc_);
    }
    catch (const cv::Exception &)
    {
        LOG_PRINT_ERR("camera","OpenCV exception while reading frame from camera device \n");
        /* 所有 OpenCV 异常一律返回失败，不让异常逃逸到 UI */
        return false;
    }
    catch (...)
    {
        LOG_PRINT_ERR("camera","unexpected exception while reading frame from camera device \n");
        return false;
    }
}
