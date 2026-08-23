/*
 * UI 主题图标绘制实现文件
 *
 * 该文件使用 QPainter 在 QPixmap 上绘制简洁几何图标，
 * 所有图标以白色绘制，确保在深色按钮背景上清晰可见。
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/6/16
 * 项目已申请版权，请勿倒卖！
 */

#include "ui/ui_theme/ui_theme.hpp"  /* 本模块接口 */

#include <QPainter>         /* QPainter 绑制引擎 */
#include <QPen>             /* 画笔 */
#include <QBrush>           /* 画刷 */
#include <QtMath>           /* qCos, qSin */

/**
 * @brief 绘制文件夹图标（矩形 + 顶部标签页折角）
 * @param size 图标边长（px）
 * @return 白色文件夹图标的 QPixmap
 */
QPixmap generate_folder_icon(int size)
{
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent); /* 透明背景 */

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing); /* 启用抗锯齿 */

    /* 白色画笔和画刷 */
    QPen pen(QColor(THEME_TEXT));
    pen.setWidthF(1.5);
    painter.setPen(pen);
    painter.setBrush(QColor(THEME_TEXT));

    /* 文件夹主体矩形（下半部分） */
    qreal margin = size * 0.12;
    qreal body_top = size * 0.35;
    QRectF body(margin, body_top,
                size - 2 * margin, size - body_top - margin);
    painter.drawRoundedRect(body, 1.5, 1.5); /* 带圆角的矩形 */

    /* 文件夹顶部标签页（左上角折角） */
    QPolygonF tab;
    tab << QPointF(margin, body_top)
        << QPointF(margin, margin)
        << QPointF(size * 0.4, margin)
        << QPointF(size * 0.5, body_top);
    painter.drawPolygon(tab);

    return pixmap;
}

/**
 * @brief 绘制相机图标（矩形机身 + 圆形镜头 + 顶部凸起）
 * @param size 图标边长（px）
 * @return 白色相机图标的 QPixmap
 */
QPixmap generate_camera_icon(int size)
{
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);

    QPen pen(QColor(THEME_TEXT));
    pen.setWidthF(1.5);
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush); /* 轮廓线，不填充 */

    /* 相机机身矩形 */
    qreal margin = size * 0.1;
    qreal body_top = size * 0.3;
    QRectF body(margin, body_top,
                size - 2 * margin, size - body_top - margin);
    painter.drawRoundedRect(body, 2, 2);

    /* 镜头圆形（机身中央偏上） */
    qreal lens_radius = size * 0.14;
    qreal cx = size * 0.5;
    qreal cy = size * 0.55;
    painter.drawEllipse(QPointF(cx, cy), lens_radius, lens_radius);

    /* 顶部凸起（闪光灯/取景器） */
    QRectF top_bump(size * 0.35, margin,
                     size * 0.2, body_top - margin + 1);
    painter.drawRoundedRect(top_bump, 1, 1);

    return pixmap;
}

/**
 * @brief 绘制文件图标（矩形 + 右上角折角）
 * @param size 图标边长（px）
 * @return 白色文件图标的 QPixmap
 */
QPixmap generate_file_icon(int size)
{
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);

    QPen pen(QColor(THEME_TEXT));
    pen.setWidthF(1.5);
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);

    qreal margin = size * 0.15;
    qreal fold = size * 0.3; /* 折角大小 */

    /* 文件轮廓：五边形（右上角折角） */
    QPolygonF outline;
    outline << QPointF(margin, margin)
            << QPointF(size - margin - fold, margin)
            << QPointF(size - margin, margin + fold)
            << QPointF(size - margin, size - margin)
            << QPointF(margin, size - margin);
    painter.drawPolygon(outline);

    /* 折角线 */
    painter.drawLine(QPointF(size - margin - fold, margin),
                     QPointF(size - margin - fold, margin + fold));
    painter.drawLine(QPointF(size - margin - fold, margin + fold),
                     QPointF(size - margin, margin + fold));

    return pixmap;
}

/**
 * @brief 绘制播放三角形图标（实心三角形）
 * @param size 图标边长（px）
 * @return 白色播放图标的 QPixmap
 */
QPixmap generate_play_icon(int size)
{
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);

    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(THEME_TEXT));

    /* 三角形三个顶点，略微右移使视觉重心居中 */
    qreal margin = size * 0.2;
    QPolygonF triangle;
    triangle << QPointF(margin, margin)
             << QPointF(margin, size - margin)
             << QPointF(size - margin, size * 0.5);
    painter.drawPolygon(triangle);

    return pixmap;
}

/**
 * @brief 绘制时钟图标（圆形 + 时针分针）
 * @param size 图标边长（px）
 * @return 白色时钟图标的 QPixmap
 */
QPixmap generate_clock_icon(int size)
{
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);

    QPen pen(QColor(THEME_TEXT));
    pen.setWidthF(1.5);
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);

    /* 时钟外圆 */
    qreal margin = size * 0.1;
    painter.drawEllipse(QRectF(margin, margin,
                                size - 2 * margin, size - 2 * margin));

    /* 时针（从中心指向 12 点方向偏右） */
    qreal cx = size * 0.5;
    qreal cy = size * 0.5;
    pen.setWidthF(2.0); /* 时针粗一些 */
    painter.setPen(pen);
    painter.drawLine(QPointF(cx, cy), QPointF(cx, size * 0.25));

    /* 分针（从中心指向 3 点方向） */
    pen.setWidthF(1.5);
    painter.setPen(pen);
    painter.drawLine(QPointF(cx, cy), QPointF(size * 0.72, cy));

    return pixmap;
}

/**
 * @brief 绘制齿轮图标（圆形 + 外圈齿状凸起）
 * @param size 图标边长（px）
 * @return 白色齿轮图标的 QPixmap
 */
QPixmap generate_gear_icon(int size)
{
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);

    QPen pen(QColor(THEME_TEXT));
    pen.setWidthF(1.5);
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);

    qreal cx = size * 0.5;
    qreal cy = size * 0.5;

    /* 内圆（轴孔） */
    qreal inner_r = size * 0.15;
    painter.drawEllipse(QPointF(cx, cy), inner_r, inner_r);

    /* 外圈 + 齿状凸起：用 8 条短线从内圆外缘向外辐射 */
    qreal mid_r = size * 0.28;
    qreal outer_r = size * 0.4;
    /* 遍历 8 个方向绘制辐射线作为齿 */
    for (int i = 0; i < 8; ++i)
    {
        qreal angle = i * 3.14159265 / 4.0; /* 每 45 度一个齿 */
        qreal x1 = cx + mid_r * qCos(angle);
        qreal y1 = cy + mid_r * qSin(angle);
        qreal x2 = cx + outer_r * qCos(angle);
        qreal y2 = cy + outer_r * qSin(angle);
        painter.drawLine(QPointF(x1, y1), QPointF(x2, y2));
    }

    /* 中圈连接各齿根 */
    painter.drawEllipse(QPointF(cx, cy), mid_r, mid_r);

    return pixmap;
}

/**
 * @brief 绘制同步图标（双向弧形箭头）
 * @param size 图标边长（px）
 * @return 白色同步图标的 QPixmap
 */
QPixmap generate_sync_icon(int size)
{
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor(THEME_TEXT), size * 0.12));

    const int cx = size / 2;
    const int cy = size / 2;
    const int r = static_cast<int>(size * 0.28);

    /* 上半弧：从左到右顺时针绘制 180° 弧线 */
    QRectF arc_rect(cx - r, cy - r, r * 2, r * 2);
    p.drawArc(arc_rect, 90 * 16, 180 * 16);

    /* 右上箭头（弧线终点） */
    QPointF arrow_tip(r * 0.7 + cx, -r * 0.7 + cy);
    QPointF p1(arrow_tip.x() - r * 0.35, arrow_tip.y() - r * 0.25);
    QPointF p2(arrow_tip.x() - r * 0.15, arrow_tip.y() + r * 0.35);
    p.drawLine(arrow_tip, p1);
    p.drawLine(arrow_tip, p2);

    /* 下半弧：从右到左逆时针绘制 180° 弧线 */
    p.drawArc(arc_rect, -90 * 16, -180 * 16);

    /* 左下箭头（弧线终点） */
    QPointF arrow_tip2(-r * 0.7 + cx, r * 0.7 + cy);
    QPointF p3(arrow_tip2.x() + r * 0.35, arrow_tip2.y() + r * 0.25);
    QPointF p4(arrow_tip2.x() + r * 0.15, arrow_tip2.y() - r * 0.35);
    p.drawLine(arrow_tip2, p3);
    p.drawLine(arrow_tip2, p4);

    p.end();
    return pixmap;
}

/**
 * @brief 绘制下载箭头图标：向下的箭头 + 底部横线
 * @param size 图标边长
 * @return 白色下载箭头图标的 QPixmap
 */
QPixmap generate_update_icon(int size)
{
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);

    QPen pen(QColor(THEME_TEXT));
    pen.setWidthF(1.8);
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    painter.setPen(pen);

    qreal cx = size * 0.5;
    /* 箭头竖线：从上中点到下方 */
    qreal top_y = size * 0.15;
    qreal bot_y = size * 0.65;
    painter.drawLine(QPointF(cx, top_y), QPointF(cx, bot_y));

    /* 箭头头部：V 形向下 */
    qreal arrow_w = size * 0.25;
    painter.drawLine(QPointF(cx - arrow_w, bot_y - size * 0.18),
                     QPointF(cx, bot_y));
    painter.drawLine(QPointF(cx + arrow_w, bot_y - size * 0.18),
                     QPointF(cx, bot_y));

    /* 底部横线（托盘） */
    qreal base_y = size * 0.82;
    painter.drawLine(QPointF(size * 0.2, base_y),
                     QPointF(size * 0.8, base_y));

    return pixmap;
}

/**
 * @brief 绘制 WiFi 信号图标（3 条弧线 + 底部圆点）
 * @param size 图标边长（px）
 * @param color 图标颜色
 * @return 指定颜色 WiFi 图标的 QPixmap
 */
QPixmap generate_wifi_icon(int size, const QColor &color)
{
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);

    qreal cx = size * 0.5;
    /* 底部圆点：下移到 0.88 位置，为弧线留出更多空间 */
    qreal dot_y = size * 0.88;
    /* 每个小圆点的半径，与原始画笔宽度 2.2 的一半接近 */
    qreal dot_r = size * 0.045;

    /* 所有绘制统一使用 QBrush 填充（drawEllipse 填充路径在 linuxfb 上已验证可行） */
    painter.setBrush(QBrush(color));
    painter.setPen(Qt::NoPen);

    /* 底部中心圆点 */
    painter.drawEllipse(QPointF(cx, dot_y), dot_r * 1.5, dot_r * 1.5);

    /* 三条弧线：用小实心圆沿弧线轨迹排列模拟，
     * 避免 drawArc 描边路径在 linuxfb 上不可见的问题 */
    for (int i = 1; i <= 2; ++i)
    {
        /* 弧线半径均匀分布：dot_y 的 1/3、2/3、3/3 */
        qreal r = dot_y * (i / 3.0);
        /* 每条弧线分布 16 个小圆点，从 210° 到 330°（上部弧线） */
        for (int j = 0; j <= 15; ++j)
        {
            /* 角度从 210° 到 330°，转换为弧度 */
            qreal angle_deg = 210.0 + j * 8.0;
            qreal angle_rad = angle_deg * M_PI / 180.0;
            /* 参数方程：x = cx + r*cos(t), y = dot_y + r*sin(t)
             * Qt 屏幕坐标 y 轴向下，sin(270°)=-1 对应弧线最高点 */
            qreal px = cx + r * qCos(angle_rad);
            qreal py = dot_y + r * qSin(angle_rad);
            painter.drawEllipse(QPointF(px, py), dot_r, dot_r);
        }
    }

    return pixmap;
}
