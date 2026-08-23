/**
 * Qt HMI 应用入口
 *
 * 该文件负责构造 QApplication 与 MainWindow，
 * 与 CLI 入口 src/main.cpp 相互独立、互不影响。
 *作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 *闲鱼号：tb43915564
 *修改日期：2026/5/24
 *项目已申请版权，请勿倒卖！
 */

#include <QApplication>                         /* Qt 应用事件循环 */
#include <QMetaType>

#include <opencv2/core.hpp>

#include "ui/qt_window/main_window.hpp"                   /* 主窗口类 */
#include "data/logger_sys/logger.hpp"                      /* 日志系统 */

/**
 * main - GUI 应用入口
 * @param argc: 命令行参数个数
 * @param argv: 命令行参数数组
 * @return: 应用退出状态码
 */
int main(int argc, char **argv)
{
    init_logger();                              /* 启动日志系统 */

    /* Qt 事件循环载体，必须在任何 QWidget 之前构造 */
    QApplication app(argc, argv);

    /* 注册 cv::Mat 元类型，确保跨线程信号槽能传递 cv::Mat */
    /* qRegisterMetaType 幂等，多次调用无副作用 */
    qRegisterMetaType<cv::Mat>("cv::Mat");

    /* 构造主窗口并显示 */
    MainWindow window;
    window.show();

    /* 进入事件循环，直到窗口关闭
    *在事件循环中，当没有事件发生时，主线程处于阻塞态，
    *此时放弃CPU控制权，exec() 底层维护一个事件队列，
    *无事件时线程调用 epoll_wait 进入阻塞，内核将其移出就绪表、加入等待表；
    *当其他线程投递事件时会触发内部唤醒管道，内核立即把线程移回就绪表，恢复 TASK_RUNNING 状态，
    *随后事件循环取出队列中的事件并执行。
    */
    int exit_code = app.exec();

    shutdown_logger();                          /* 关闭日志系统 */
    return exit_code;
}
