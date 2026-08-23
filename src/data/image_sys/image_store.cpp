/**
 * 图片保存与缓存清理模块接口实现。
 *
 * 该文件负责根据配方策略决定是否保存图片、创建目录并输出图片路径，
 * 以及在磁盘不足时清理最旧日期目录下的 OK 图片，为图片追溯闭环提供统一入口。
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/7/4
 * 项目已申请版权，请勿倒卖！
 */

#include "data/image_sys/image_store.hpp"

#include <cerrno>
#include <cstdio>
#include <cstring>     /* strcmp */
#include <ctime>

#include <algorithm>   /* std::sort */
#include <dirent.h>    /* opendir, readdir, closedir */
#include <string>
#include <vector>

#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>


#include <opencv2/imgcodecs.hpp>

#include "data/database_sys/record_repository.hpp"

#include "data/logger_sys/logger.hpp"


/* 文件作用域图片保存开关（仅 image_store 模块内部可见）*/
static bool g_save_disabled = false;

/* 设置图片保存开关 */
void set_save_disabled(bool disabled)
{
    g_save_disabled = disabled;
}

/* 获取图片保存开关状态 */
bool is_save_disabled()
{
    return g_save_disabled;
}

/**
 * normalize_path_separator - 统一路径分隔符为 /
 * @path: 原始路径
 * @return: 规范化后的路径
 */
static std::string normalize_path_separator(const std::string &path)
{
    std::string normalized_path = path;
    std::size_t index = 0;

    for (index = 0; index < normalized_path.size(); ++index)
    {
        if (normalized_path[index] == '\\')
        {
            normalized_path[index] = '/';
        }
    }

    return normalized_path;
}

/**
 * build_date_string - 生成按日期分目录使用的字符串
 * @return: YYYY-MM-DD 格式日期字符串
 */
static std::string build_date_string()
{
    std::time_t current_time = std::time(nullptr);/*得到当前时间的秒级时间戳*/
    std::tm local_time{};
    char date_buffer[16] = {0};

    localtime_r(&current_time, &local_time);/*将当前时间转换为本地时间*/

    /*按照 YYYY-MM-DD 格式生成日期字符串 */
    if (std::strftime(date_buffer, sizeof(date_buffer), "%Y-%m-%d", &local_time) == 0)
    {
        LOG_PRINT_ERR("data","strftime failed");
        return "unknown-date";
    }

    return date_buffer;
}

/**
 * build_file_timestamp - 生成图片文件名使用的时间戳字符串
 * @return: YYYYMMDD_HHMMSS 格式时间戳字符串
 */
static std::string build_file_timestamp()
{
    std::time_t current_time = std::time(nullptr);
    std::tm local_time{};
    char time_buffer[32] = {0};

    localtime_r(&current_time, &local_time);/*将当前时间转换为本地时间*/

    if (std::strftime(time_buffer, sizeof(time_buffer), "%Y%m%d_%H%M%S", &local_time) == 0)
    {
        LOG_PRINT_ERR("data","strftime failed");
        return "unknown_time";
    }

    return time_buffer;
}

/**
 * create_single_directory - 创建单层目录
 * @path: 目录路径
 * @return: 成功返回 0，失败返回 -1
 */
static int create_single_directory(const std::string &path)
{
    /* 创建单层目录 */
    if (mkdir(path.c_str(), 0755) != 0)/*0755表示目录权限，rwxr-xr-xr */
    {
        struct stat path_stat{};

        /* 如果目录已经存在且是目录类型，则返回成功 */
        if (errno == EEXIST && stat(path.c_str(), &path_stat) == 0 && S_ISDIR(path_stat.st_mode))
        {
            LOG_PRINT_WARN("data","directory already exists");
            return 0;
        }

        LOG_PRINT_ERR("data","mkdir failed");
        return -1;
    }

    return 0;
}

/**
 * remove_directory_if_exists - 删除空目录
 * @path: 目录路径
 */
static void remove_directory_if_exists(const std::string &path)
{
    rmdir(path.c_str());/*删除空目录 */
}

/**
 * create_directory_recursive - 递归创建目录
 * @path: 目录路径，使用 / 作为分隔符
 * @return: 成功返回 0，失败返回 -1
 */
static int create_directory_recursive(const std::string &path)
{
    std::string current_path;
    std::size_t index = 0;

    if (path.empty())
    {
        return -1;
    }

    for (index = 0; index < path.size(); ++index)
    {
        current_path += path[index];

        if (path[index] != '/')
        {
            continue;
        }

        if (current_path.size() == 1)/* 根目录/无需创建 */
        {
            continue;
        }

        current_path.erase(current_path.size() - 1);/*去掉末尾的 '/' */
        if (create_single_directory(current_path) != 0)
        {
            return -1;
        }
        current_path += '/';
    }

    return create_single_directory(path);
}

/**
 * reached_cleanup_root - 判断是否已经回收到根目录边界
 * @current_path: 当前正在删除的目录
 * @root_dir:     配置中的图片根目录
 * @return:       已到达回收边界返回 true，否则返回 false
 */
static bool reached_cleanup_root(const std::string &current_path,
                                 const std::string &root_dir)
{
    return current_path == root_dir || current_path + "/" == root_dir;
}

/**
 * cleanup_saved_image_artifacts - 回收图片保存失败后残留的文件和空目录
 * @saved_image_path: 目标图片路径
 * @root_dir:         配置中的图片根目录
 */
static void cleanup_saved_image_artifacts(const std::string &saved_image_path,
                                          const std::string &root_dir)
{
    std::string current_path;
    std::string normalized_root_dir = normalize_path_separator(root_dir);/*统一路径分隔符为 '/' */
    std::size_t last_separator = std::string::npos;

    if (saved_image_path.empty())
    {
        LOG_PRINT_ERR("data","saved_image_path is empty");
        return;
    }

    std::remove(saved_image_path.c_str());

    last_separator = saved_image_path.find_last_of('/');
    if (last_separator == std::string::npos)
    {
        LOG_PRINT_ERR("data","saved_image_path is invalid");
        return;
    }

    current_path = saved_image_path.substr(0, last_separator);
    while (!current_path.empty())
    {
        remove_directory_if_exists(current_path);/*删除空目录 */
        if (reached_cleanup_root(current_path, normalized_root_dir))
        {
            break;
        }

        last_separator = current_path.find_last_of('/');/*查找最后一个路径分隔符 */
        if (last_separator == std::string::npos)
        {
            break;
        }

        /*截取字符串开头到最后一个路径分隔符的位置 */
        current_path = current_path.substr(0, last_separator);
    }
}

/**
 * should_save_image - 根据策略判断当前图像是否需要保存
 * @recipe: 当前检测配方
 * @result: 当前检测结果
 * @current_index: 当前检测序号，从 1 开始
 * @return: 需要保存返回 true，否则返回 false
 */
static bool should_save_image(const recipe_config &recipe,
                              const inspection_result &result,
                              int current_index)
{
    if (recipe.image_save.policy == "all")/*如果是全部保存策略*/
    {
        return true;
    }

    if (recipe.image_save.policy == "ng_only")/*如果是仅保存不合格图片策略*/
    {
        return !result.pass;
    }

    if (recipe.image_save.policy == "sampled")/*如果是采样保存策略*/
    {
        /* 按照采样间隔保存图片 */
        return (current_index % recipe.image_save.sample_interval) == 0;
    }

    return false;
}

/**
 * build_image_path - 组装图片保存路径
 * @recipe: 当前检测配方
 * @result: 当前检测结果
 * @current_index: 当前检测序号
 * @return: 图片完整保存路径
 */
static std::string build_image_path(const recipe_config &recipe,
                                    const inspection_result &result,
                                    int current_index)
{
    std::string root_dir = normalize_path_separator(recipe.image_save.root_dir);/*统一路径分隔符为 '/' */
    std::string status_dir = result.pass ? "ok" : "ng";
    std::string date_dir = build_date_string();                                 /*构建日期目录字符串 */
    std::string file_name = build_file_timestamp() + "_" + std::to_string(current_index) + ".png";

    return root_dir + "/" +
           date_dir + "/" +
           recipe.product_code + "/" +
           status_dir + "/" +
           file_name;
}

/**
 * save_image_if_needed - 按配方策略决定是否保存图片
 * @db_path: SQLite 数据库路径，用于 sampled 策略统计历史检测次数
 * @recipe:  当前检测配方
 * @result:  当前检测结果
 * @image:   待保存图像
 * @saved_image_path: 输出图片路径；不保存时返回空字符串
 * @return: 成功返回 0，失败返回 -1
 */
int save_image_if_needed(const std::string &db_path,
                         const recipe_config &recipe,
                         const inspection_result &result,
                         const cv::Mat &image,
                         std::string &saved_image_path)
{
    int record_count = 0;
    int current_index = 0;
    std::size_t last_separator = std::string::npos;
    std::string directory_path;

    saved_image_path.clear();//默认不保存图片，输出路径置空

    /* 磁盘空间不足时全局禁止保存，静默跳过 */
    if (g_save_disabled)
    {
        LOG_PRINT_WARN("data","save disabled, image will be discarded");
        return 0;
    }

    if (image.empty())
    {
        LOG_PRINT_ERR("data","image is empty");
        return -1;
    }

    /* 统计历史检测次数 */
    if (count_records(db_path, record_count) != 0)
    {
        LOG_PRINT_ERR("data","failed to count records");
        return -1;
    }

    current_index = record_count + 1;
    if (!should_save_image(recipe, result, current_index))/*查看当前策略是否需要保存图片*/
    {
        LOG_PRINT_WARN("data","image will be discarded according to save policy");
        return 0;
    }

    /* 构建图片保存路径 */
    saved_image_path = build_image_path(recipe, result, current_index);
    last_separator = saved_image_path.find_last_of('/');
    if (last_separator == std::string::npos)
    {
        LOG_PRINT_ERR("data","invalid saved_image_path");
        return -1;
    }

    directory_path = saved_image_path.substr(0, last_separator);/*提取目录路径部分 */
    if (create_directory_recursive(directory_path) != 0)        /*递归创建目录，确保保存路径存在*/
    {
        LOG_PRINT_ERR("data","failed to create directory");
        /*回收已创建的目录和文件*/
        cleanup_saved_image_artifacts(saved_image_path, recipe.image_save.root_dir);
        saved_image_path.clear();
        return -1;
    }

    if (!cv::imwrite(saved_image_path, image))                  /*保存图像到指定路径 */
    {
        LOG_PRINT_ERR("data","failed to save image");
        /*保存图像失败，回收已创建的目录和文件*/
        cleanup_saved_image_artifacts(saved_image_path, recipe.image_save.root_dir);
        saved_image_path.clear();
        return -1;
    }

    return 0;
}

/* ---- 图片缓存清理 ---- */

/**
 * cleanup_ok_images - 清理图片根目录下最旧日期目录中的全部 OK 图片
 *
 * 图片目录结构: <rootDir>/YYYY-MM-DD/<product>/ok/*.png
 * 策略：取名称最小的日期目录（即最旧的日期），
 *       遍历其下所有产品型号子目录中 ok/ 子目录内的文件，
 *       删除后回收空目录。
 *
 * @param root_dir 图片根目录路径
 * @return 成功删除的文件数量，-1 表示出错
 */
int cleanup_ok_images(const std::string &root_dir)
{
    if (root_dir.empty())
    {
        return 0;
    }

    /* 打开图片根目录，收集所有 YYYY-MM-DD 格式的日期子目录名 */
    DIR *root_dir_ptr = opendir(root_dir.c_str());
    if (root_dir_ptr == nullptr)
    {
        LOG_PRINT_ERR("data","failed to open root directory");
        return -1;
    }

    std::vector<std::string> date_dirs;
    struct dirent *entry = nullptr;
    while ((entry = readdir(root_dir_ptr)) != nullptr)
    {
        /* 跳过 . 和 .. */
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
        {
            continue;
        }

        /* 只处理目录 */
        std::string full_path = root_dir + "/" + entry->d_name;
        struct stat path_stat {};
        if (stat(full_path.c_str(), &path_stat) != 0 || !S_ISDIR(path_stat.st_mode))
        {
            continue;
        }

        /* 仅收集 YYYY-MM-DD 格式的日期目录 */
        const char *name = entry->d_name;
        if (std::strlen(name) == 10 && name[4] == '-' && name[7] == '-')
        {
            date_dirs.push_back(name);
        }
    }
    closedir(root_dir_ptr);

    if (date_dirs.empty())
    {
        LOG_PRINT_WARN("data","no date directories found");
        return 0;
    }

    /* 按名称（日期字符串）升序排列，取最旧的 */
    std::sort(date_dirs.begin(), date_dirs.end());
    const std::string &oldest_date = date_dirs.front();/* 获取最旧日期目录名 */
    std::string oldest_path = root_dir + "/" + oldest_date;/* 构建最旧日期目录路径 */

    /* 遍历最旧日期目录下的产品型号子目录 */
    int deleted_count = 0;/* 删除的文件数量 */
    DIR *date_dir = opendir(oldest_path.c_str());
    if (date_dir == nullptr)
    {
        LOG_PRINT_ERR("data","failed to open date directory");
        return -1;
    }

    while ((entry = readdir(date_dir)) != nullptr)
    {
        /* 跳过 . 和 .. */
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
        {
            continue;
        }

        /* 构建产品型号子目录路径 */
        std::string product_path = oldest_path + "/" + entry->d_name;
        struct stat product_stat {};
        /* 检查产品目录是否存在且为目录 */
        if (stat(product_path.c_str(), &product_stat) != 0 || !S_ISDIR(product_stat.st_mode))
        {
            continue;
        }

        /* 构建 ok 子目录路径 */
        std::string ok_dir = product_path + "/ok";
        DIR *ok_dir_ptr = opendir(ok_dir.c_str());
        if (ok_dir_ptr == nullptr)
        {
            continue; /* 该产品下没有 ok 目录，跳过 */
        }

        /* 删除 ok 目录下的所有文件 */
        struct dirent *file_entry = nullptr;
        while ((file_entry = readdir(ok_dir_ptr)) != nullptr)
        {
            if (strcmp(file_entry->d_name, ".") == 0 || strcmp(file_entry->d_name, "..") == 0)
            {
                continue;
            }

            std::string file_path = ok_dir + "/" + file_entry->d_name;
            if (remove(file_path.c_str()) == 0)
            {
                ++deleted_count;
            }
        }
        closedir(ok_dir_ptr);

        /* 回收空 ok 目录 */
        if (rmdir(ok_dir.c_str()) != 0)
        {
            LOG_PRINT_WARN("data","failed to remove directory");

        }

        /* 回收空产品目录 */
        if (rmdir(product_path.c_str()) != 0)
        {
            LOG_PRINT_WARN("data","failed to remove directory");
           
        }
    }
    closedir(date_dir);

    /* 回收空日期目录 */
    if (rmdir(oldest_path.c_str()) != 0)
    {   
        LOG_PRINT_WARN("data","failed to remove directory");
    
    }

    return deleted_count;
}