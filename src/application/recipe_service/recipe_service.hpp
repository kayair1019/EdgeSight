/*
 * recipe_service.hpp - 配方加载服务头文件
 *
 * 该文件声明 RecipeService：包装 load_recipe_from_file()，
 * 把异常转换为结果对象，使上层调用者无需处理异常。
 *
 * 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
 * 闲鱼号：tb43915564
 * 修改日期：2026/5/30
 * 项目已申请版权，请勿倒卖！
 */

#ifndef RECIPE_SERVICE_HPP
#define RECIPE_SERVICE_HPP

#include <string>

#include "core/recipe_parse/recipe.hpp"

/* 配方加载结果，包含成功标志、配方对象和错误信息 */
typedef struct {
    bool success;                   /* 加载是否成功 */
    recipe_config recipe;           /* 成功时的配方对象 */
    std::string error_message;      /* 失败时的错误信息 */
} recipe_load_result;

/**
 * RecipeService - 配方加载服务
 *
 * 包装底层 load_recipe_from_file()，
 * 将异常转换为结果对象返回，便于 UI 和 CLI 统一处理。
 */
class RecipeService
{
public:
    /**
     * @brief 加载配方文件
     * @param path 配方 JSON 文件路径
     * @return 加载结果，包含成功标志和配方对象或错误信息
     */
    recipe_load_result load_recipe(const std::string &path) const;
};

#endif /* RECIPE_SERVICE_HPP */
