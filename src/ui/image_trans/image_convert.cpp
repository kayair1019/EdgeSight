/**
 * Qt 图像转换工具实现文件
 *
 * 该文件负责把 cv::Mat（灰度或 BGR）转换为 QImage，
 * 并通过 copy() 保证 QImage 拥有独立的像素缓冲，
 * 避免 cv::Mat 释放后出现悬垂指针。
 * 同时提供 draw_inspection_overlay() 纯函数用于在图像上绘制 NG 红框。
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/7/2
 * 项目已申请版权，请勿倒卖！
 */

#include "ui/image_trans/image_convert.hpp"                 /* 本模块接口 */

#include <opencv2/imgproc.hpp>                  /* cv::cvtColor 色彩空间转换 */

/**
 * mat_to_qimage - 将 OpenCV Mat 转换为 QImage，方便在QT中显示
 * @param mat: OpenCV Mat 对象
 * @return: 转换后的 QImage 对象
 */
QImage mat_to_qimage(const cv::Mat &mat)
{
    /* 空 Mat 直接返回空 QImage，保持函数对异常输入的容错性 */
    if (mat.empty())
    {
        return QImage();
    }

    /* 灰度图分支：直接用 Format_Grayscale8 构造并深拷贝 */
    if (mat.type() == CV_8UC1)
    {
        /* 利用现有像素缓冲构造浅拷贝 QImage */
        /*实例化一个QImage对象image带参数，然后就会调用构造函数，将参数传递进去，处理成QT能
        显示的图像，后边再返回深拷贝，得到一个新的图像副本*/
        QImage image(mat.data,                      // 图像数据指针
                     mat.cols,                      // 图像宽度
                     mat.rows,                      // 图像高度
                     static_cast<int>(mat.step),    // 每行字节
                     QImage::Format_Grayscale8);    // 图像格式
        /* 返回深拷贝，解耦与 cv::Mat 的生命周期 */
        return image.copy();
    }

    /* BGR 三通道分支：OpenCV 是 BGR，QImage::Format_RGB888 是 RGB，需要 swap */
    if (mat.type() == CV_8UC3)
    {
        /* 利用现有像素缓冲构造浅拷贝 QImage */
        QImage image(mat.data,
                     mat.cols,
                     mat.rows,
                     static_cast<int>(mat.step),
                     QImage::Format_RGB888);
        /* rgbSwapped 内部会生成一份新缓冲，天然解耦，无需再 copy */
        return image.rgbSwapped();
    }

    /* 其他类型兜底：先统一转 BGR，再走 BGR 分支逻辑 */
    cv::Mat bgr;
    /* 此处假设输入为单通道，若为多通道 cvtColor 会抛异常；
     * 对当前 HMI 场景（仅加载 PNG/JPG/BMP）已足够 */
    cv::cvtColor(mat, bgr, cv::COLOR_GRAY2BGR);

    /* 构造 QImage，再 swap + copy 解耦 bgr 生命周期 */
    QImage image(bgr.data,
                 bgr.cols,
                 bgr.rows,
                 static_cast<int>(bgr.step),
                 QImage::Format_RGB888);
    return image.rgbSwapped().copy();
}

/**
 * @brief 在图像上绘制 NG 检测点的红框标注
 * @param image 原始 BGR 图像（会被 clone，不修改原图）
 * @param result 检测结果
 * @param recipe 配方（用于获取 ROI 区域）
 * @return 标注后的 BGR 图像；输入为空时返回空 Mat
 */
cv::Mat draw_inspection_overlay(const cv::Mat &image,
                                const inspection_result &result,
                                const recipe_config &recipe)
{
    /* 空图直接返回 */
    if (image.empty())
    {
        return cv::Mat();
    }

    /* clone 原图避免污染 */
    cv::Mat display = image.clone();

    /* 遍历每个检测点，未通过则画红框 */
    for (std::size_t index = 0; index < result.items.size(); ++index)
    {
        /* 通过的点位跳过 */
        if (result.items[index].pass)
        {
            continue;
        }
        /* 防御：索引不能越界 recipe 的 checkpoints */
        if (index >= recipe.checkpoints.size())
        {
            break;
        }

        /* 从配方获取 ROI 区域并绘制红框 */
        const roi_config &roi = recipe.checkpoints[index].roi;
        cv::rectangle(display,
            cv::Rect(roi.x, roi.y, roi.width, roi.height),
            cv::Scalar(0, 0, 255),      /* BGR 红色 */
            2);
    }

    return display;
}
