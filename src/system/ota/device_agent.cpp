/*
 * OTA 设备代理实现文件
 *
 * 该文件实现 DeviceAgent 的完整 OTA 升级流程：
 * - 通过 popen/system 调用系统命令（wget/sha256sum/tar/init.d）
 * - HTTP 下载升级包、SHA256 校验、原子部署、自动回滚
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/7/4
 * 项目已申请版权，请勿倒卖！
 */

#include "system/ota/device_agent.hpp"

#include <cstdlib>      /* std::getenv */
#include <fstream>      /* ifstream, ofstream */
#include <sstream>      /* stringstream */
#include <algorithm>    /* std::transform */

#include <nlohmann/json.hpp>  /* JSON 解析（项目 include/nlohmann/json.hpp） */
#include "data/logger_sys/logger.hpp"  /* 日志宏 */

/* 暂存区文件名常量 */
#define OTA_MANIFEST_FILENAME   "manifest.json"
#define OTA_PACKAGE_FILENAME    "update.tar.gz"
/* wget 超时参数（兼容 BusyBox wget，不支持 --tries） */
#define OTA_WGET_OPTS           "-q -T 30"

/* ---- 构造函数 / 析构函数 ---- */

/**
 * @brief 构造 OTA 代理对象
 * @param config OTA 配置参数
 * @return 无
 */
DeviceAgent::DeviceAgent(const ota_config &config)
    : QObject(nullptr)
    , config_(config)
    , state_(OTA_IDLE)
{
    /* 检查环境变量 OTA_SERVER_URL，若存在则覆盖默认的 server_url，
     * 解决板端默认连接 127.0.0.1 无法访问远程 Nginx 服务器的问题，
     * env_server_url_ 生命周期由 std::string 自动管理，无需手动释放 */
    const char *env_url = std::getenv("OTA_SERVER_URL");
    if (env_url != nullptr && env_url[0] != '\0')
    {
        env_server_url_ = env_url;
        config_.server_url = env_server_url_.c_str();
        LOG_PRINT_INFO("OTA", "server_url overridden by OTA_SERVER_URL: %s", env_url);
    }
}

/**
 * @brief 析构 OTA 代理对象
 * @return 无
 */
DeviceAgent::~DeviceAgent()
{
}

/* ---- 公共接口 ---- */

/**
 * @brief 初始化：创建暂存目录，读取当前版本号
 * @return 无
 */
void DeviceAgent::initialize()
{
    /* 创建暂存目录 */
    std::string mkdir_cmd = "mkdir -p " + std::string(config_.staging_dir);
    int ret = shell_utils::exec_command_code(mkdir_cmd);/*执行命令并获取退出码*/
    if (ret != 0)
    {
        LOG_PRINT_ERR("OTA", "Failed to create staging directory: %s", config_.staging_dir);
        state_ = OTA_ERROR;
        emit state_changed(OTA_ERROR,
            QString::fromUtf8("Failed to create staging directory"));
        return;
    }

    /* 读取当前版本号 */
    current_version_ = get_current_version();
    emit state_changed(OTA_IDLE,
        QString::fromUtf8("OTA ready, current version: ")
        + QString::fromStdString(current_version_));
}

/**
 * @brief 获取当前版本号（从 version.txt 读取）
 * @return 版本号字符串，读取失败返回 "unknown"
 */
std::string DeviceAgent::get_current_version() const
{
    std::ifstream file(config_.version_file);/*打开版本文件*/
    if (!file.is_open())/*检查文件是否成功打开*/
    {
        return "unknown";
    }
    std::string version;
    std::getline(file, version);/*读取文件内容保存到 version 变量中*/
    /* 去除末尾回车/换行 */
    while (!version.empty()
           && (version.back() == '\r' || version.back() == '\n'))
    {
        version.pop_back();
    }
    return version.empty() ? "unknown" : version;
}

/**
 * @brief 获取当前 OTA 状态
 * @return 状态枚举值
 */
ota_state DeviceAgent::get_state() const
{
    return state_;
}

/* ---- 版本检查 ---- */

/**
 * @brief 取消升级检查，将状态复位为 OTA_IDLE
 * @return 无
 */
void DeviceAgent::cancel_check()
{
    state_ = OTA_IDLE;
    emit state_changed(OTA_IDLE,
        QString::fromUtf8("Update cancelled"));
}

/**
 * @brief 手动触发版本检查（在工作线程中执行）
 * @return 无
 */
void DeviceAgent::check_for_update()
{
    state_ = OTA_CHECKING;
    emit state_changed(OTA_CHECKING,
        QString::fromUtf8("Checking for updates..."));

    /* 下载 manifest.json */
    if (!download_manifest())
    {
        LOG_PRINT_ERR("OTA", "Failed to download manifest from %s", config_.server_url);
        state_ = OTA_IDLE;
        emit update_finished(false,
            QString::fromUtf8("Failed to download version manifest"));
        return;
    }

    /* 解析 manifest */
    manifest_ = parse_manifest();
    if (!manifest_.valid)
    {
        state_ = OTA_IDLE;
        emit update_finished(false,
            QString::fromUtf8("Failed to parse version manifest"));
        return;
    }

    /* 版本比较：相同版本则无需升级 */
    if (manifest_.version == current_version_)
    {
        state_ = OTA_IDLE;
        emit update_finished(true,
            QString::fromUtf8("Already up to date (")
            + QString::fromStdString(current_version_) + ")");
        return;
    }

    LOG_PRINT_INFO("OTA", "Update available: %s", manifest_.version.c_str());
    /* 发现新版本，通知 UI；状态保持 OTA_CHECKING 等待用户决策，
     * 用户点 Yes 时 start_update() 将状态流转为 DOWNLOADING，
     * 用户点 No 时由 MainWindow 调用 cancel_check() 复位为 IDLE */
    emit update_available(
        QString::fromStdString(manifest_.version),
        QString::fromStdString(manifest_.release_notes));
    
}

/* ---- 完整升级流程 ---- */

/**
 * @brief 执行完整升级流程：下载 → 校验 → 部署 → 重启
 * @return 无
 */
void DeviceAgent::start_update()
{
    /* 下载升级包 */
    state_ = OTA_DOWNLOADING;
    emit state_changed(OTA_DOWNLOADING,
        QString::fromUtf8("Downloading update package..."));

    if (!download_package(manifest_.package_url))
    {
        state_ = OTA_ERROR;
        cleanup_staging();
        emit update_finished(false,
            QString::fromUtf8("Failed to download update package"));
        LOG_PRINT_ERR("OTA", "Failed to download update package");
        return;
    }

    /* SHA256 校验 */
    state_ = OTA_VERIFYING;
    emit state_changed(OTA_VERIFYING,
        QString::fromUtf8("Verifying package integrity..."));

    if (!verify_checksum(manifest_.sha256))
    {
        LOG_PRINT_ERR("OTA", "SHA256 checksum mismatch for %s", OTA_PACKAGE_FILENAME);
        state_ = OTA_ERROR;
        cleanup_staging();
        emit update_finished(false,
            QString::fromUtf8("SHA256 checksum mismatch"));
        return;
    }

    /* 部署新版本 */
    state_ = OTA_DEPLOYING;
    emit state_changed(OTA_DEPLOYING,
        QString::fromUtf8("Deploying new version..."));

    if (!deploy_update(manifest_.version))
    {
        state_ = OTA_ERROR;
        cleanup_staging();
        emit update_finished(false,
            QString::fromUtf8("Failed to deploy update"));
        return;
    }

    /* 清理暂存区 */
    cleanup_staging();

    /* 必须在 restart_service() 之前 emit，因为 init.d restart 会杀进程 */
    state_ = OTA_RESTARTING;
    emit state_changed(OTA_RESTARTING,
        QString::fromUtf8("Restarting service..."));
    

    /*重启守护脚本，从而在后台执行新二进制可执行文件 */
    restart_service();
}

/* ---- 启动自检与回滚 ---- */

/**
 * @brief 启动自检：检查关键文件是否存在，失败则回滚
 * @return 无
 */
void DeviceAgent::run_self_check()
{
    /* 检查 version.txt */
    std::ifstream version_test(config_.version_file);
    bool version_ok = version_test.good();
    if(!version_ok)
    {
        LOG_PRINT_ERR("OTA", "Version file missing or corrupted: %s", config_.version_file);
    }

    /* 检查 demo_recipe.json */
    std::string recipe_path =
        std::string(config_.install_dir) + "/config/demo_recipe.json";
    std::ifstream recipe_test(recipe_path);
    bool recipe_ok = recipe_test.good();
    if(!recipe_ok)
    {
        LOG_PRINT_ERR("OTA", "Recipe file missing or corrupted: %s", recipe_path.c_str());
    }

    if (version_ok && recipe_ok)
    {
        emit state_changed(OTA_IDLE,
            QString::fromUtf8("Self-check pass!"));
        return;
    }

    /* 自检失败，执行回滚 */
    state_ = OTA_ROLLBACK;
    emit state_changed(OTA_ROLLBACK,
        QString::fromUtf8("Self-check failed, rolling back..."));
    rollback();
}

/**
 * @brief 回滚：从 .bak 恢复旧二进制、配方文件和版本号并重启
 * @return 无
 */
void DeviceAgent::rollback()
{
    std::string binary_path = std::string(config_.install_dir)
        + "/bin/" + config_.binary_name;
    std::string bak_path = binary_path + ".bak";
    std::string config_dir = std::string(config_.install_dir) + "/config";
    std::string config_bak_dir = config_dir + ".bak";
    std::string ver_file_path(config_.version_file);
    std::string ver_bak_path = ver_file_path + ".bak";

    /* 检查二进制 .bak 是否存在 */
    /*定义一个文件输入流对象bak_test，以读取的方式打开bak_path*/
    std::ifstream bak_test(bak_path);
    if (!bak_test.good())
    {
        emit update_finished(false,
            QString::fromUtf8("Rollback failed: backup not found"));
        return;
    }

    /* 用 .bak 覆盖当前二进制（使用 cp 保留 .bak，防止后续回滚时无备份可用） */
    std::string cp_cmd = "cp -f " + bak_path + " " + binary_path;
    if (shell_utils::exec_command_code(cp_cmd) != 0)
    {
        emit update_finished(false,
            QString::fromUtf8("Rollback failed: cannot restore backup"));
        return;
    }

    /* 恢复配方文件备份（如果存在） */
    std::ifstream config_bak_test(config_bak_dir);
    if (config_bak_test.good())
    {
        shell_utils::exec_command_code("rm -rf " + config_dir);
        shell_utils::exec_command_code("mv " + config_bak_dir + " " + config_dir);
    }
    else
    {
        LOG_PRINT_ERR("OTA", "Config backup not found, cannot restore");
    }

    /* 恢复版本号文件备份（如果存在） */
    std::ifstream ver_bak_test(ver_bak_path);
    if (ver_bak_test.good())
    {
        if (shell_utils::exec_command_code("cp " + ver_bak_path + " " + ver_file_path) != 0)
        {
            LOG_PRINT_ERR("OTA", "Failed to restore version file from backup");
        }
        else
        {
            LOG_PRINT_INFO("OTA", "Version file restored from backup");
        }
    }

    /* 通知 UI 回滚完成，即将重启 */
    emit update_finished(false,
        QString::fromUtf8("Rollback complete. Restarting with previous version..."));

    restart_service();
}

/* ---- 私有：下载与解析 ---- */

/**
 * @brief 下载 manifest.json 到暂存目录
 * @return 下载成功返回 true
 */
bool DeviceAgent::download_manifest()
{
    std::string url = std::string(config_.server_url)
        + "/" + OTA_MANIFEST_FILENAME;
    std::string output = std::string(config_.staging_dir)
        + "/" + OTA_MANIFEST_FILENAME;
    std::string cmd = "wget " OTA_WGET_OPTS " -O "
        + output + " " + url + " 2>&1";
    return shell_utils::exec_command_code(cmd) == 0;
}

/**
 * @brief 解析 manifest.json（使用 nlohmann/json）
 * @return 解析结果，valid 字段标识是否成功
 */
remote_manifest DeviceAgent::parse_manifest() const
{
    remote_manifest result;
    result.valid = false;

    std::string path = std::string(config_.staging_dir)
        + "/" + OTA_MANIFEST_FILENAME;
    /*读取 manifest.json 文件*/
    std::ifstream file(path);
    if (!file.is_open())
    {
        return result;
    }

    try
    {
        /* 解析 JSON 文件 */
        nlohmann::json data = nlohmann::json::parse(file);
        /* 检查必须的字段 */
        /* 必须包含 version、packageUrl、sha256 */
        if (!data.contains("version")
            || !data.contains("packageUrl")
            || !data.contains("sha256"))
        {
            return result;
        }
        /* 获取版本号、升级包 URL 和 SHA256 值 */
        result.version = data.at("version").get<std::string>();
        result.package_url = data.at("packageUrl").get<std::string>();
        result.sha256 = data.at("sha256").get<std::string>();
        /* 获取可选的 releaseNotes */
        /* releaseNotes 可选 */
        if (data.contains("releaseNotes"))
        {
            result.release_notes =
                data.at("releaseNotes").get<std::string>();
        }
        result.valid = !result.version.empty()
                    && !result.package_url.empty()
                    && !result.sha256.empty();
    }
    catch (const nlohmann::json::exception &e)
    {
        LOG_PRINT_ERR("OTA", "JSON parse error: %s", e.what());
    }
    return result;
}

/**
 * @brief 下载升级包
 * @param url 下载 URL
 * @return 下载成功返回 true
 */
bool DeviceAgent::download_package(const std::string &url)
{
    std::string output = std::string(config_.staging_dir)
        + "/" + OTA_PACKAGE_FILENAME;
    std::string cmd = "wget " OTA_WGET_OPTS " -O "
        + output + " " + url + " 2>&1";
    return shell_utils::exec_command_code(cmd) == 0;
}

/* ---- 私有：校验与部署 ---- */

/**
 * @brief 校验 SHA256
 * @param expected_sha256 期望值
 * @return 匹配返回 true
 */
bool DeviceAgent::verify_checksum(const std::string &expected_sha256)
{
    std::string package = std::string(config_.staging_dir)
        + "/" + OTA_PACKAGE_FILENAME;
    /*执行系统命令，sha256sum是Linux自带命令，用于计算哈希值，2>&1表示将错误输出重定向到标准输出*/
    std::string output = shell_utils::exec_command("sha256sum " + package + " 2>&1");

    /* sha256sum 输出格式：<hash>  <filename> */
    std::size_t space_pos = output.find(' ');/*查找空格位置，用于分割哈希值和文件名*/
    if (space_pos == std::string::npos)
    {
        return false;
    }
    /*提取实际哈希值*/
    std::string actual_sha256 = output.substr(0, space_pos);
    /*比较前转为小写，避免大小写不一致导致校验失败*/
    std::string actual_lower = actual_sha256;
    std::string expected_lower = expected_sha256;
    std::transform(actual_lower.begin(), actual_lower.end(), actual_lower.begin(), ::tolower);
    std::transform(expected_lower.begin(), expected_lower.end(), expected_lower.begin(), ::tolower);
    /*比较实际哈希值与期望哈希值*/
    return actual_lower == expected_lower;
}

/**
 * @brief 部署升级包：备份 → 解压 → 原子替换 → 更新版本文件
 * @param new_version 新版本号
 * @return 部署成功返回 true
 */
bool DeviceAgent::deploy_update(const std::string &new_version)
{
    /*定义可执行文件路径*/
    std::string bin_dir = std::string(config_.install_dir) + "/bin/";
    std::string binary_path = bin_dir + config_.binary_name;
    /*定义备份文件*/
    std::string bak_path = binary_path + ".bak";
    /*定义新二进制文件*/
    std::string new_binary = binary_path + ".new";
    /*定义暂存目录路径*/
    std::string staging(config_.staging_dir);
    /*定义升级包路径*/
    std::string package = staging + "/" + OTA_PACKAGE_FILENAME;
    /*定义解压目录路径*/
    std::string extract_dir = staging + "/extracted";
    /*定义配方目录路径*/
    std::string config_dir = std::string(config_.install_dir) + "/config";
    /*定义配方备份路径*/
    std::string config_bak_dir = config_dir + ".bak";

    /* 1. 备份当前二进制 */
    if (shell_utils::exec_command_code("cp " + binary_path + " " + bak_path) != 0)
    {
        return false;
    }

    /* 2. 备份当前配方文件目录 */
    shell_utils::exec_command_code("rm -rf " + config_bak_dir);
    if (shell_utils::exec_command_code("cp -r " + config_dir + " " + config_bak_dir) != 0)
    {
        LOG_PRINT_WARN("OTA", "Failed to backup config directory, continuing without config backup");
    }

    /* 3. 创建解压目录并解压 */
    shell_utils::exec_command_code("mkdir -p " + extract_dir);
    if (shell_utils::exec_command_code("tar -xzf " + package
            + " -C " + extract_dir + " --strip-components=1") != 0)
    {
        return false;
    }

    /* 4. 移动新二进制到暂存位置 */
    std::string extracted_bin = extract_dir + "/" + config_.binary_name;
    if (shell_utils::exec_command_code("mv " + extracted_bin + " " + new_binary) != 0)
    {
        return false;
    }

    /* 5. 原子替换二进制（ext3 下 rename 是原子操作） */
    if (shell_utils::exec_command_code("mv " + new_binary + " " + binary_path) != 0)
    {
        /* 替换失败，回滚备份 */
        shell_utils::exec_command_code("mv " + bak_path + " " + binary_path);
        return false;
    }

    /* 6. 部署配方文件：将解压出的配方文件覆盖到 config 目录 */
    if (shell_utils::exec_command_code("cp -r " + extract_dir + "/. " + config_dir + "/") != 0)
    {
        LOG_PRINT_ERR("OTA", "Failed to deploy config files, rolling back");
        /* 配方部署失败，回滚二进制和配方 */
        shell_utils::exec_command_code("mv " + bak_path + " " + binary_path);
        shell_utils::exec_command_code("rm -rf " + config_dir);
        shell_utils::exec_command_code("mv " + config_bak_dir + " " + config_dir);
        return false;
    }

    /* 7. 备份当前版本文件，再写入新版本号*/
    {
        std::string ver_file_path(config_.version_file);
        std::string ver_bak_path = ver_file_path + ".bak";
        /* 备份当前版本文件为 version.txt.bak，供回滚时恢复 */
        if (shell_utils::exec_command_code("cp " + ver_file_path + " " + ver_bak_path) != 0)
        {
            LOG_PRINT_WARN("OTA", "Failed to backup version file, rollback will not restore version");
        }

        std::ofstream ver_file(ver_file_path);
        if (!ver_file.is_open())
        {
            LOG_PRINT_ERR("OTA", "Cannot open version file for writing: %s", config_.version_file);
            /* 写入失败，从备份恢复版本文件 */
            shell_utils::exec_command_code("cp " + ver_bak_path + " " + ver_file_path);
            /* 回滚二进制和配方 */
            shell_utils::exec_command_code("mv " + bak_path + " " + binary_path);
            shell_utils::exec_command_code("rm -rf " + config_dir);
            shell_utils::exec_command_code("mv " + config_bak_dir + " " + config_dir);
            return false;
        }
        ver_file << new_version;/* 写入新版本号到ver_file */
        if (!ver_file.good())
        {
            LOG_PRINT_ERR("OTA", "Failed to write version to %s", config_.version_file);
            /* 写入失败，从备份恢复版本文件 */
            shell_utils::exec_command_code("cp " + ver_bak_path + " " + ver_file_path);
            shell_utils::exec_command_code("mv " + bak_path + " " + binary_path);
            shell_utils::exec_command_code("rm -rf " + config_dir);
            shell_utils::exec_command_code("mv " + config_bak_dir + " " + config_dir);
            return false;
        }
        LOG_PRINT_INFO("OTA", "Wrote new version %s", new_version.c_str());
    }

#if 0
    /* 8. 清理配方备份（部署成功后不再需要） */
    shell_utils::exec_command_code("rm -rf " + config_bak_dir);
#endif

    return true;
}

/* ---- 私有：服务控制与清理 ---- */

/**
 * @brief 通过 init.d 脚本重启应用
 * 执行 /etc/init.d/vision-gui restart，当前进程会被杀掉
 * 注意：此函数调用后当前进程会被杀掉，后续代码不会执行
 * @return 无
 */
void DeviceAgent::restart_service()
{
    shell_utils::exec_command_code(std::string(config_.init_script) + " restart");
}

/**
 * @brief 清理暂存目录内容
 * @return 无
 */
void DeviceAgent::cleanup_staging()
{
    shell_utils::exec_command_code("rm -rf "
        + std::string(config_.staging_dir) + "/*");
}

/* ---- 公共：单文件下载与上传 ---- */

/**
 * @brief 从 OTA 服务器下载单个文件到本地路径
 * @param remote_filename 服务器上的文件名（如 "demo_recipe.json"）
 * @param local_path 本地完整路径
 * @return 下载成功返回 true
 */
bool DeviceAgent::download_file(const std::string &remote_filename,
                                const std::string &local_path)
{
    /* 构造下载 URL: <server_url>/ota/recipes/<filename> */
    std::string url = std::string(config_.server_url) + "/ota/recipes/" + remote_filename;

    /* -O 指定输出路径，-q 静默模式，超时 10s,下载文件到本地 */
    std::string cmd = "wget -q -O " + local_path + " " + url + " -T 10";
    if (shell_utils::exec_command_code(cmd) != 0)
    {
        LOG_PRINT_ERR("OTA", "download_file failed: %s", url.c_str());
        return false;
    }

    return true;
}

/**
 * @brief 上传本地文件到 OTA 服务器
 * @param local_path 本地文件完整路径
 * @param remote_filename 服务器上的目标文件名
 * @return 上传成功返回 true
 */
bool DeviceAgent::upload_file(const std::string &local_path,
                              const std::string &remote_filename)
{
    /* 构造上传 URL: <server_url>/ota/recipes/<filename> */
    std::string url = std::string(config_.server_url) + "/ota/recipes/" + remote_filename;

    /* curl -T 执行 PUT 上传，-s 静默，超时 10s */
    std::string cmd = "curl -s -T " + local_path + " " + url + " --connect-timeout 10";
    if (shell_utils::exec_command_code(cmd) != 0)
    {
        LOG_PRINT_ERR("OTA", "upload_file failed: %s", url.c_str());
        return false;
    }

    return true;
}

/**
 * @brief 上传 CSV 文件到远端服务器 /ota/csv/ 目录
 * @param local_path 本地 CSV 文件完整路径
 * @param remote_filename 服务器端目标文件名
 * @return 上传成功返回 true
 */
bool DeviceAgent::upload_csv_file(const std::string &local_path,
                                  const std::string &remote_filename)
{
    /* 构造上传 URL: <server_url>/ota/csv/<filename> */
    std::string url = std::string(env_server_url_.empty() ? config_.server_url : env_server_url_.c_str())
                      + "/ota/csv/" + remote_filename;

    /* curl -T 执行 PUT 上传，-s 静默，超时 10s；单引号包裹路径防空格注入 */
    std::string cmd = "curl -s -T '" + local_path + "' " + url + " --connect-timeout 10";
    if (shell_utils::exec_command_code(cmd) != 0)
    {
        LOG_PRINT_ERR("OTA", "upload_csv_file failed: %s", url.c_str());
        return false;
    }

    return true;
}

/**
 * @brief 上传图片文件到远端服务器 /ota/picture/ 目录
 * @param local_path 本地图片文件完整路径
 * @param remote_filename 服务器端目标文件名
 * @return 上传成功返回 true
 */
bool DeviceAgent::upload_image_file(const std::string &local_path,
                                     const std::string &remote_filename)
{
    /* 输入校验：空路径或文件名直接返回失败 */
    if (local_path.empty() || remote_filename.empty())
    {
        LOG_PRINT_ERR("OTA", "upload_image_file: empty path or filename");
        return false;
    }

    /* 路径穿越防护：禁止 ../ 防止写入 Nginx 目录外 */
    if (remote_filename.find("../") != std::string::npos
        || remote_filename.find("..\\") != std::string::npos)
    {
        LOG_PRINT_ERR("OTA", "upload_image_file: path traversal detected in filename");
        return false;
    }

    /* 构造上传 URL: <server_url>/ota/picture/<filename>，优先使用环境变量覆盖 */
    std::string url = std::string(env_server_url_.empty() ? config_.server_url : env_server_url_.c_str())
                      + "/ota/picture/" + remote_filename;

    /* curl -s -T 执行 PUT 上传，单引号包裹路径防空格注入，超时 10s */
    std::string cmd = "curl -s -T '" + local_path + "' " + url + " --connect-timeout 10";
    if (shell_utils::exec_command_code(cmd) != 0)
    {
        LOG_PRINT_ERR("OTA", "upload_image_file failed: %s", url.c_str());
        return false;
    }

    return true;
}

/* ---- 公共槽：异步文件下载与上传 ---- */

/**
 * @brief 异步下载文件（在 OTA 工作线程中执行，完成后发射 file_transfer_finished 信号）
 * @param remote_filename 服务器端文件名
 * @param local_path 本地保存路径
 */
void DeviceAgent::do_download_file(const QString &remote_filename, const QString &local_path)
{
    /* 调用同步下载接口 */
    bool ok = download_file(remote_filename.toStdString(), local_path.toStdString());

    /* 通过信号将结果回传给 UI 线程 */
    if (ok)
    {
        emit file_transfer_finished(true,
            QString::fromUtf8("Import completed: ") + remote_filename);
    }
    else
    {
        emit file_transfer_finished(false,
            QString::fromUtf8("Server unreachable"));
    }
}

/**
 * @brief 异步上传文件（在 OTA 工作线程中执行，完成后发射 file_transfer_finished 信号）
 * @param local_path 本地文件路径
 * @param remote_filename 服务器端目标文件名
 */
void DeviceAgent::do_upload_file(const QString &local_path, const QString &remote_filename)
{
    /* 调用同步上传接口 */
    bool ok = upload_file(local_path.toStdString(), remote_filename.toStdString());

    /* 通过信号将结果回传给 UI 线程 */
    if (ok)
    {
        emit file_transfer_finished(true,
            QString::fromUtf8("Export completed"));
    }
    else
    {
        emit file_transfer_finished(false,
            QString::fromUtf8("Upload failed"));
    }
}

/**
 * @brief 异步上传 CSV 文件（在 OTA 工作线程中执行，完成后发射 file_transfer_finished 信号）
 * @param local_path 本地 CSV 文件路径
 * @param remote_filename 服务器端目标文件名
 */
void DeviceAgent::do_upload_csv_file(const QString &local_path, const QString &remote_filename)
{
    /* 调用同步上传接口 */
    bool ok = upload_csv_file(local_path.toStdString(), remote_filename.toStdString());

    /* 通过信号将结果回传给 UI 线程 */
    if (ok)
    {
        emit file_transfer_finished(true,
            QString::fromUtf8("CSV upload completed: ") + remote_filename);
    }
    else
    {
        emit file_transfer_finished(false,
            QString::fromUtf8("CSV upload failed"));
    }
}

/**
 * @brief 异步上传图片文件（在 OTA 工作线程中执行，完成后发射 file_transfer_finished 信号）
 * @param local_path 本地图片文件路径
 * @param remote_filename 服务器端目标文件名
 */
void DeviceAgent::do_upload_image_file(const QString &local_path, const QString &remote_filename)
{
    /* 调用同步上传接口 */
    bool ok = upload_image_file(local_path.toStdString(), remote_filename.toStdString());

    /* 通过信号将结果回传给 UI 线程 */
    if (ok)
    {
        emit file_transfer_finished(true,
            QString::fromUtf8("Image upload completed: ") + remote_filename);
    }
    else
    {
        emit file_transfer_finished(false,
            QString::fromUtf8("Image upload failed"));
    }
}

/* ---- 公共槽：获取服务器配方文件列表 ---- */

/**
 * @brief 异步获取服务器端 /ota/recipes/ 下的配方文件名列表
 */
void DeviceAgent::do_list_recipe_files()
{
    /* 构造 URL */
    std::string url = std::string(config_.server_url) + "/ota/recipes/";

    /* wget 获取 autoindex 页面，grep 提取 href，过滤 ../ */
    std::string cmd = "wget -q -T 5 -O - " + url + " 2>/dev/null"
        " | grep -o 'href=\"[^\"]*\"'"
        " | grep -v '../'"
        " | sed 's/href=\"//;s/\"//'";

    std::string output = shell_utils::exec_command(cmd);

    /* 输出为空时说明服务器不可达或命令失败 */
    if (output.empty())
    {
        LOG_PRINT_ERR("OTA", "do_list_recipe_files: server unreachable or empty response\n");
        emit recipe_file_list_ready(QStringList());
        return;
    }

    /* 按换行分割为文件名列表 */
    QStringList files;
    std::istringstream stream(output);/* 定义输入字符串流 */
    std::string line;/* 定义字符串变量 */
    while (std::getline(stream, line))/*从output中获取一行数据并存储在line中 */
    {
        /* 去除末尾回车 */
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n'
            || line.back() == ' ' || line.back() == '\t'))
        {
            line.pop_back();/* 删除字符串中最后一个字符*/
        }
        /* 去除头部空白 */
        while (!line.empty() && (line.front() == ' ' || line.front() == '\t'))
        {
            line.erase(0, 1);/* 去除头部空白 */
        }
        if (!line.empty())
        {
            files.append(QString::fromStdString(line));/* 将文件名添加到列表中 */
        }
    }

    /* 通过信号将文件名列表回传给 UI 线程 */
    emit recipe_file_list_ready(files);
}
