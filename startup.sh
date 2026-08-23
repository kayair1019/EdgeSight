#!/usr/bin/env bash
# startup.sh - 交互式启动脚本，支持 Ubuntu 主机和 i.MX6ULL 板端
#
# 在 Ubuntu 主机 (x86_64) 上运行时：使用 ./build/ 下的本地编译产物
# 在 i.MX6ULL 板子 (armv7l) 上运行时：自动解压部署包并运行 ARM 二进制
#
# 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
# 闲鱼号：tb43915564
# 修改日期：2026/6/11
# 项目已申请版权，请勿倒卖！

# "$0"表示传递给脚本的第一个参数，即脚本本身的路径。
#通过dirname命令获取脚本所在的目录，然后使用cd命令切换到该目录，
#最后使用pwd命令获取当前目录的绝对路径并赋值给变量script_dir。
script_dir="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
cd "$script_dir" || exit 1

# 检测当前运行架构
arch=$(uname -m)

# ============================================================
# ARM 板端模式 (armv7l)
# ============================================================
if [[ "$arch" == "armv7l" || "$arch" == "arm" || "$arch" == "aarch64" ]]; then

    echo "==========================================="
    echo " Vision Inspection Terminal (Board Mode)"
    echo "==========================================="
    echo ""

    # 如果存在未解压的部署包，自动解压
    if [[ -f "vision_deploy.tar.gz" && ! -x "./bin/vision_demo" ]]; then
        echo "Extracting deployment package..."
        rm -rf bin lib config samples 2>/dev/null
        if ! tar -xzf vision_deploy.tar.gz --strip-components=1; then
            echo "[Error] Extraction failed. Please check vision_deploy.tar.gz integrity."
            exit 1
        fi
        echo "Extraction complete."
        echo ""
    fi

    # 检查二进制是否存在
    binary_path="./bin/vision_demo"
    gui_path="./bin/vision_gui"
    config_path="./config/demo_recipe.json"

    # 确保程序运行前所需的可执行文件可用
    # -e 检查文件是否存在
    # -x 检查文件是否具有可执行权限
    # fi 代表结束符，与 if 配套使用。
    if [[ ! -e "$binary_path" || ! -x "$binary_path" ]]; then
        echo "[Error] $binary_path not found or not executable."
        echo "Please ensure vision_deploy.tar.gz is in this directory."
        exit 1
    fi

    # 设置动态库搜索路径，包含本地 lib 目录
    export LD_LIBRARY_PATH="$script_dir/lib:${LD_LIBRARY_PATH:-}"

    echo "Please select mode:"
    echo "  0  Detect mode"
    echo "  1  Query mode"
    echo "  2  Export mode"
    echo "  3  GUI mode (requires display)"
    echo ""
    read -r -p "Enter mode [0/1/2/3]: " mode

    case "$mode" in
        0)
            # 读取用户输入，保存到相应的变量中
            read -r -p "Image path or directory (must exist, e.g. ./samples/ok/001.jpg): " image_path
            read -r -p "Recipe path (press Enter for default): " recipe_path
            read -r -p "Database path (press Enter for default): " db_path
            read -r -p "Operator name (press Enter to skip): " operator_name
            read -r -p "ROI override x,y,w,h (press Enter to skip): " roi_value
            read -r -p "Threshold override (press Enter to skip): " threshold_value

            # 设置配方文件的环境变量
            export VISION_RECIPE_PATH="./config/demo_recipe.json"

            command_args=("$binary_path" "detect" "$image_path")

            # 如果用户未输入配方路径，使用默认配方
            if [[ -z "$recipe_path" && -f "$config_path" ]]; then
                command_args+=("--recipe" "$config_path")
            # 如果recipe_path不为空，就执行，-n表示检查字符串是否非空
            elif [[ -n "$recipe_path" ]]; then
                command_args+=("--recipe" "$recipe_path")
            fi
            if [[ -n "$db_path" ]]; then
                command_args+=("--db" "$db_path")
            fi
            if [[ -n "$operator_name" ]]; then
                command_args+=("--operator" "$operator_name")
            fi
            if [[ -n "$roi_value" ]]; then
                command_args+=("--roi" "$roi_value")
            fi
            if [[ -n "$threshold_value" ]]; then
                command_args+=("--threshold" "$threshold_value")
            fi
            ;;
        1)
            read -r -p "Database path (press Enter for default): " db_path
            read -r -p "Result filter ok/ng (press Enter to skip): " result_value
            read -r -p "Product code (press Enter to skip): " product_value
            read -r -p "Start time YYYY-MM-DD HH:MM:SS (press Enter to skip): " start_time
            read -r -p "End time YYYY-MM-DD HH:MM:SS (press Enter to skip): " end_time
            read -r -p "Limit (press Enter to skip): " limit_value

            command_args=("$binary_path" "query")
            if [[ -n "$db_path" ]]; then
                command_args+=("--db" "$db_path")
            fi
            if [[ -n "$result_value" ]]; then
                command_args+=("--result" "$result_value")
            fi
            if [[ -n "$product_value" ]]; then
                command_args+=("--product" "$product_value")
            fi
            if [[ -n "$start_time" ]]; then
                command_args+=("--start-time" "$start_time")
            fi
            if [[ -n "$end_time" ]]; then
                command_args+=("--end-time" "$end_time")
            fi

            if [[ -n "$limit_value" ]]; then
                command_args+=("--limit" "$limit_value")
            fi
            ;;
        2)
            read -r -p "CSV output path(must exist): " csv_path
            if [[ -z "$csv_path" ]]; then
                echo "[Error] CSV output path is required."
                exit 1
            fi
            read -r -p "Database path (press Enter for default): " db_path
            read -r -p "Result filter ok/ng (press Enter to skip): " result_value
            read -r -p "Product code (press Enter to skip): " product_value
            read -r -p "Start time YYYY-MM-DD HH:MM:SS (press Enter to skip): " start_time
            read -r -p "End time YYYY-MM-DD HH:MM:SS (press Enter to skip): " end_time
            read -r -p "Limit (press Enter to skip): " limit_value

            command_args=("$binary_path" "export" "$csv_path")
            if [[ -n "$db_path" ]]; then
                command_args+=("--db" "$db_path")
            fi
            if [[ -n "$result_value" ]]; then
                command_args+=("--result" "$result_value")
            fi
            if [[ -n "$product_value" ]]; then
                command_args+=("--product" "$product_value")
            fi
            if [[ -n "$start_time" ]]; then
                command_args+=("--start-time" "$start_time")
            fi
            if [[ -n "$end_time" ]]; then
                command_args+=("--end-time" "$end_time")
            fi
            if [[ -n "$limit_value" ]]; then
                command_args+=("--limit" "$limit_value")
            fi
            ;;
        3)
            if [[ ! -e "$gui_path" || ! -x "$gui_path" ]]; then
                echo "[Error] $gui_path not found. GUI binary not deployed."
                exit 1
            fi
            # 设置环境变量配方路径
            export VISION_RECIPE_PATH="./config/demo_recipe.json"
            # 摄像头设备索引，默认 0 对应 /dev/video0；若摄像头在其他节点，修改此值（如 2 对应 /dev/video2）
            export VISION_CAMERA_INDEX="${VISION_CAMERA_INDEX:-2}"
            export OTA_SERVER_URL="http://192.168.1.6:8888"
            export VISION_GATEWAY_IP="${VISION_GATEWAY_IP:-192.168.1.1}"  # 网络检查网关 IP
            export TZ="CST-8"  # 时区设为北京时间，解决日志/GUI 时间比实际慢 8 小时
            export VISION_NTP_SERVER="${VISION_NTP_SERVER:-pool.ntp.org}"  # NTP 服务器地址
            command_args=("$gui_path")
            ;;
        *)
            echo "[Error] Invalid mode. Please enter 0, 1, 2 or 3."
            exit 1
            ;;
    esac

    printf 'Executing:'
    printf ' %q' "${command_args[@]}"
    printf '\n\n'

    "${command_args[@]}"

    exit $?
fi

# ============================================================
# x86_64 主机模式（保持原有逻辑）
# ============================================================

binary_path="./build/vision_demo"

if [[ ! -e "$binary_path" || ! -x "$binary_path" ]]; then
    echo "[Error] $binary_path not found or not executable."
    echo "Please build vision_demo first (./rebuild.sh)."
    exit 1
fi

echo "Please select mode:"
echo "  0  Detect mode"
echo "  1  Query mode"
echo "  2  Export mode"
echo "  3  Test mode (run unit tests)"
echo "  4  GUI mode (launch graphical interface)"
echo ""
read -r -p "Enter mode [0/1/2/3/4]: " mode

case "$mode" in
    0)
        read -r -p "Image path or directory (required): " image_path
        if [[ -z "$image_path" ]]; then
            echo "[Error] Image path is required."
            exit 1
        fi
        read -r -p "Recipe path (press Enter for default): " recipe_path
        read -r -p "Database path (press Enter to skip): " db_path
        read -r -p "Operator name (press Enter to skip): " operator_name
        read -r -p "ROI override x,y,w,h (press Enter to skip): " roi_value
        read -r -p "Threshold override (press Enter to skip): " threshold_value

        config_path="./demo_recipe.json"

        command_args=("$binary_path" "detect" "$image_path")

        # 如果用户未输入配方路径，使用默认配方
        if [[ -z "$recipe_path" && -f "$config_path" ]]; then
            command_args+=("--recipe" "$config_path")
        elif [[ -n "$recipe_path" ]]; then
            command_args+=("--recipe" "$recipe_path")
        fi
        if [[ -n "$db_path" ]]; then
            command_args+=("--db" "$db_path")
        fi
        if [[ -n "$operator_name" ]]; then
            command_args+=("--operator" "$operator_name")
        fi
        if [[ -n "$roi_value" ]]; then
            command_args+=("--roi" "$roi_value")
        fi
        if [[ -n "$threshold_value" ]]; then
            command_args+=("--threshold" "$threshold_value")
        fi
        ;;
    1)
        read -r -p "Database path (press Enter to skip): " db_path
        read -r -p "Result filter ok/ng (press Enter to skip): " result_value
        read -r -p "Product code (press Enter to skip): " product_value
        read -r -p "Start time YYYY-MM-DD HH:MM:SS (press Enter to skip): " start_time
        read -r -p "End time YYYY-MM-DD HH:MM:SS (press Enter to skip): " end_time
        read -r -p "Limit (press Enter to skip): " limit_value

        command_args=("$binary_path" "query")
        if [[ -n "$db_path" ]]; then
            command_args+=("--db" "$db_path")
        fi
        if [[ -n "$result_value" ]]; then
            command_args+=("--result" "$result_value")
        fi
        if [[ -n "$product_value" ]]; then
            command_args+=("--product" "$product_value")
        fi
        if [[ -n "$start_time" ]]; then
            command_args+=("--start-time" "$start_time")
        fi
        if [[ -n "$end_time" ]]; then
            command_args+=("--end-time" "$end_time")
        fi
        if [[ -n "$limit_value" ]]; then
            command_args+=("--limit" "$limit_value")
        fi
        ;;
    2)
        read -r -p "CSV output path (required): " csv_path
        if [[ -z "$csv_path" ]]; then
            echo "[Error] CSV output path is required."
            exit 1
        fi
        read -r -p "Database path (press Enter to skip): " db_path
        read -r -p "Result filter ok/ng (press Enter to skip): " result_value
        read -r -p "Product code (press Enter to skip): " product_value
        read -r -p "Start time YYYY-MM-DD HH:MM:SS (press Enter to skip): " start_time
        read -r -p "End time YYYY-MM-DD HH:MM:SS (press Enter to skip): " end_time
        read -r -p "Limit (press Enter to skip): " limit_value

        command_args=("$binary_path" "export" "$csv_path")
        if [[ -n "$db_path" ]]; then
            command_args+=("--db" "$db_path")
        fi
        if [[ -n "$result_value" ]]; then
            command_args+=("--result" "$result_value")
        fi
        if [[ -n "$product_value" ]]; then
            command_args+=("--product" "$product_value")
        fi
        if [[ -n "$start_time" ]]; then
            command_args+=("--start-time" "$start_time")
        fi
        if [[ -n "$end_time" ]]; then
            command_args+=("--end-time" "$end_time")
        fi
        if [[ -n "$limit_value" ]]; then
            command_args+=("--limit" "$limit_value")
        fi
        ;;
    3)
        echo "Running unit tests..."
        if ! cd "./build"; then
            echo "[Error] Unable to change to build directory."
            exit 1
        fi
        command_args=("ctest" "--test-dir" "build" "--output-on-failure")
        ;;
    4)
        gui_path="./build/vision_gui"
        if [[ ! -e "$gui_path" || ! -x "$gui_path" ]]; then
            echo "[Error] $gui_path not found or not executable."
            echo "Please build vision_gui first."
            exit 1
        fi
        export VISION_RECIPE_PATH="./demo_recipe.json"
        # 摄像头设备索引，默认 0 对应 /dev/video0；若摄像头在其他节点，修改此值（如 2 对应 /dev/video2）
        export VISION_CAMERA_INDEX="${VISION_CAMERA_INDEX:-0}"
        command_args=("$gui_path")
        ;;
    *)
        echo "[Error] Invalid mode. Please enter 0, 1, 2, 3 or 4."
        exit 1
        ;;
esac

printf 'Executing:'
printf ' %q' "${command_args[@]}"
printf '\n'

# [@] 表示将数组中的每个元素作为单独的参数传递给命令，这样可以正确处理包含空格的参数,并执行
"${command_args[@]}"
