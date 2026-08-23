/*
 * OTA 设备代理头文件
 *
 * 该文件声明 DeviceAgent 类与 OTA 相关数据结构：
 * - ota_config：OTA 运行参数配置
 * - ota_state：OTA 状态机枚举
 * - DeviceAgent：通过 HTTP 下载升级包、SHA256 校验、原子部署、自动回滚
 *
 * DeviceAgent 设计为 QObject 子类，通过 moveToThread 在工作线程中执行，
 * 避免下载/校验/解压等阻塞操作冻结 UI 线程。
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/7/4
 * 项目已申请版权，请勿倒卖！
 */

#ifndef DEVICE_AGENT_HPP
#define DEVICE_AGENT_HPP

#include <QObject>
#include <QString>
#include <QStringList>
#include <string>

#include "core/shell_utils/shell_utils.hpp"

/* OTA 默认配置常量 */
#define OTA_DEFAULT_SERVER_URL      "http://192.168.1.6:8888"
#define OTA_DEFAULT_INSTALL_DIR     "/opt/platform"
#define OTA_DEFAULT_STAGING_DIR     "/opt/platform/ota_staging"
#define OTA_DEFAULT_BINARY_NAME     "vision_gui"
#define OTA_DEFAULT_VERSION_FILE    "/opt/platform/version/version.txt"
#define OTA_DEFAULT_INIT_SCRIPT     "/etc/init.d/vision-gui"

/* OTA 配置结构体 */
typedef struct {
    const char *server_url;       /* 远程服务器地址 */
    const char *install_dir;      /* 安装根目录 */
    const char *staging_dir;      /* OTA 暂存目录 */
    const char *binary_name;      /* 二进制文件名 */
    const char *version_file;     /* 版本文件路径 */
    const char *init_script;      /* init.d 启动脚本路径 */
} ota_config;

/* OTA 状态枚举 */
typedef enum {
    OTA_IDLE,         /* 空闲 */
    OTA_CHECKING,     /* 正在检查远程版本 */
    OTA_DOWNLOADING,  /* 正在下载升级包 */
    OTA_VERIFYING,    /* 正在校验完整性 */
    OTA_DEPLOYING,    /* 正在部署新版本 */
    OTA_RESTARTING,   /* 正在重启服务 */
    OTA_ROLLBACK,     /* 正在回滚到旧版本 */
    OTA_ERROR         /* 升级失败 */
} ota_state;

/* 远程版本清单解析结果 */
typedef struct {
    std::string version;        /* 远程版本号 */
    std::string package_url;    /* 升级包下载 URL */
    std::string sha256;         /* 升级包 SHA256 哈希 */
    std::string release_notes;  /* 版本说明 */
    bool valid;                 /* 解析是否成功 */
} remote_manifest;

/**
 * DeviceAgent - OTA 升级代理
 *
 * 使用方式：
 *  1. 构造后调用 moveToThread(QThread*) 迁移到工作线程
 *  2. 启动线程
 *  3. UI 通过 check_for_update() 触发版本检查
 *  4. 监听 update_available / update_finished 信号获取结果
 */
class DeviceAgent : public QObject
{
    Q_OBJECT

public:
    /**
     * @brief 构造 OTA 代理
     * @param config OTA 配置，默认使用板端标准路径
     */
    DeviceAgent(const ota_config &config = {
        OTA_DEFAULT_SERVER_URL,
        OTA_DEFAULT_INSTALL_DIR,
        OTA_DEFAULT_STAGING_DIR,
        OTA_DEFAULT_BINARY_NAME,
        OTA_DEFAULT_VERSION_FILE,
        OTA_DEFAULT_INIT_SCRIPT
    });

    ~DeviceAgent();

    /**
     * @brief 获取当前版本号（从 version.txt 读取）
     * @return 版本号字符串，读取失败返回 "unknown"
     */
    std::string get_current_version() const;

    /**
     * @brief 获取当前 OTA 状态
     * @return 状态枚举值
     */
    ota_state get_state() const;

    /**
     * @brief 从 OTA 服务器下载单个文件到本地路径
     * @param remote_filename 服务器上的文件名（如 "demo_recipe.json"）
     * @param local_path 本地完整路径（如 "/opt/platform/config/demo_recipe.json"）
     * @return 下载成功返回 true
     */
    bool download_file(const std::string &remote_filename,
                       const std::string &local_path);

    /**
     * @brief 上传本地文件到 OTA 服务器
     * @param local_path 本地文件完整路径
     * @param remote_filename 服务器上的目标文件名
     * @return 上传成功返回 true
     */
    bool upload_file(const std::string &local_path,
                     const std::string &remote_filename);

    /**
     * @brief 上传 CSV 文件到远端服务器 /ota/csv/ 目录
     * @param local_path 本地 CSV 文件完整路径
     * @param remote_filename 服务器端目标文件名
     * @return 上传成功返回 true
     */
    bool upload_csv_file(const std::string &local_path,
                         const std::string &remote_filename);

    /**
     * @brief 上传图片文件到远端服务器 /ota/picture/ 目录
     * @param local_path 本地图片文件完整路径
     * @param remote_filename 服务器端目标文件名
     * @return 上传成功返回 true
     */
    bool upload_image_file(const std::string &local_path,
                           const std::string &remote_filename);

public slots:
    /**
     * @brief 异步下载文件（在 OTA 工作线程中执行，完成后发射 file_transfer_finished 信号）
     * @param remote_filename 服务器端文件名
     * @param local_path 本地保存路径
     */
    void do_download_file(const QString &remote_filename, const QString &local_path);

    /**
     * @brief 异步上传文件（在 OTA 工作线程中执行，完成后发射 file_transfer_finished 信号）
     * @param local_path 本地文件路径
     * @param remote_filename 服务器端目标文件名
     */
    void do_upload_file(const QString &local_path, const QString &remote_filename);

    /**
     * @brief 异步上传 CSV 文件（在 OTA 工作线程中执行，完成后发射 file_transfer_finished 信号）
     * @param local_path 本地 CSV 文件路径
     * @param remote_filename 服务器端目标文件名
     */
    void do_upload_csv_file(const QString &local_path, const QString &remote_filename);

    /**
     * @brief 异步上传图片文件（在 OTA 工作线程中执行，完成后发射 file_transfer_finished 信号）
     * @param local_path 本地图片文件路径
     * @param remote_filename 服务器端目标文件名
     */
    void do_upload_image_file(const QString &local_path, const QString &remote_filename);

    /**
     * @brief 异步获取服务器端配方文件列表（完成后发射 recipe_file_list_ready 信号）
     */
    void do_list_recipe_files();
    /**
     * @brief 初始化：创建暂存目录、读取当前版本
     * 无返回值，通过 state_changed 信号通知结果
     */
    void initialize();
    /**
     * @brief 取消升级检查，将状态复位为 OTA_IDLE
     * 由 UI 在用户拒绝升级时调用
     */
    void cancel_check();

    /**
     * @brief 手动触发版本检查（在工作线程中执行）
     * 检查完成后若有新版本，发射 update_available 信号
     */
    void check_for_update();

    /**
     * @brief 执行完整升级流程：下载 → 校验 → 部署 → 重启
     * 由 UI 在收到 update_available 后用户确认时调用
     */
    void start_update();

    /**
     * @brief 启动自检：检查版本文件和配方是否存在
     * 自检失败时自动回滚到 .bak 版本
     */
    void run_self_check();

signals:
    /**
     * @brief OTA 状态变化通知
     * @param state 当前状态
     * @param message 状态描述文字
     */
    void state_changed(int state, const QString &message);

    /**
     * @brief 发现新版本通知
     * @param new_version 远程版本号
     * @param notes 版本说明
     */
    void update_available(const QString &new_version, const QString &notes);

    /**
     * @brief 升级完成通知
     * @param success 是否成功
     * @param message 结果描述
     */
    void update_finished(bool success, const QString &message);

    /**
     * @brief 单文件传输完成通知（下载/上传均使用）
     * @param success true=传输成功，false=传输失败
     * @param message 结果描述
     */
    void file_transfer_finished(bool success, const QString &message);

    /**
     * @brief 配方文件列表获取完成信号
     * @param files 服务器端 /ota/recipes/ 下的文件名列表
     */
    void recipe_file_list_ready(const QStringList &files);

private:
    /**
     * @brief 下载 manifest.json 到暂存目录
     * @return 下载成功返回 true
     */
    bool download_manifest();

    /**
     * @brief 解析 manifest.json 为 remote_manifest 结构体
     * @return 解析结果，valid 字段标识是否成功
     */
    remote_manifest parse_manifest() const;

    /**
     * @brief 从远程下载升级包到暂存目录
     * @param url 下载 URL
     * @return 下载成功返回 true
     */
    bool download_package(const std::string &url);

    /**
     * @brief 校验下载包的 SHA256
     * @param expected_sha256 期望的哈希值
     * @return 匹配返回 true
     */
    bool verify_checksum(const std::string &expected_sha256);

    /**
     * @brief 部署升级包：备份 → 解压 → 原子替换 → 更新版本文件
     * @param new_version 新版本号
     * @return 部署成功返回 true
     */
    bool deploy_update(const std::string &new_version);

    /**
     * @brief 通过 init.d 脚本重启应用
     */
    void restart_service();

    /**
     * @brief 回滚：从 .bak 恢复旧二进制、配方文件和版本号并重启
     */
    void rollback();

    /**
     * @brief 清理暂存目录内容
     */
    void cleanup_staging();

    ota_config config_;         /* OTA 配置 */
    ota_state state_;           /* 当前状态 */
    std::string current_version_; /* 缓存的当前版本号 */
    remote_manifest manifest_;  /* 已下载的远程清单缓存 */
    std::string env_server_url_; /* 环境变量覆盖的 server_url（生命周期由 std::string 管理） */
};

#endif /* DEVICE_AGENT_HPP */
