/*
 * recipe_service.cpp - 配方加载服务实现文件
 *
 * 该文件实现 RecipeService::load_recipe，
 * 调用底层 load_recipe_from_file() 并将异常捕获为结果对象。
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/5/30
 * 项目已申请版权，请勿倒卖！
 */

#include "application/recipe_service/recipe_service.hpp"       /* 本模块接口 */

#include <exception>                            /* std::exception */

#include "data/logger_sys/logger.hpp"                      /* LOG_PRINT_ERR */

/**
 * @brief 加载配方文件，将异常转换为结果对象
 * @param path 配方 JSON 文件路径
 * @return 加载结果，成功时 success=true 且 recipe 有效；失败时 success=false 且 error_message 非空
 */
recipe_load_result RecipeService::load_recipe(const std::string &path) const
{
    recipe_load_result result{};

    try
    {
        /* 调用底层配方加载接口 */
        result.recipe = load_recipe_from_file(path);
        result.success = true;
    }
    catch (const std::exception &error)
    {
        /* 捕获异常并转换为结果对象 */
        result.success = false;
        result.error_message = error.what();
        LOG_PRINT_ERR("application", "load recipe failed\n");
    }

    return result;
}
