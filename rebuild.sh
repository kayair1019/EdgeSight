#!/usr/bin/env bash
# rebuild.sh - 构建脚本，支持本地编译和交叉编译+打包
#
# 模式 0: 本地编译（Ubuntu x86，完整构建含 GUI）
# 模式 1: 交叉编译（ARM i.MX6ULL，仅 CLI + 自动打包 vision_deploy.tar.gz）
# 模式 2: 交叉编译（ARM i.MX6ULL，CLI + GUI + 自动打包 vision_deploy.tar.gz）
#
# 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
# 闲鱼号：tb43915564
# 修改日期：2026/6/11
# 项目已申请版权，请勿倒卖！

# 脚本开始
set -euo pipefail


# 获取脚本所在目录
script_dir="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
current_dir="$(pwd)"

# 确保当前目录与脚本所在目录一致
if [[ "$current_dir" != "$script_dir" ]]; then
    echo "[Error] current directory must match the script directory." >&2
    exit 1
fi

# 检查 CMakeLists.txt 是否存在，-f表示文件存在且是普通文件
if [[ ! -f "$script_dir/CMakeLists.txt" ]]; then
    echo "[Error] CMakeLists.txt not found in the script directory." >&2
    exit 1
fi

echo "==========================================="
echo " Vision Inspection Terminal - Build System"
echo "==========================================="
echo ""
echo "Please select build mode:"
echo "  0  Native build (Ubuntu x86, full build with GUI)"
echo "  1  Cross-compile (ARM i.MX6ULL, CLI only + auto package)"
echo "  2  Cross-compile (ARM i.MX6ULL, CLI + GUI + auto package)"
echo ""
# 提示用户输入模式
read -r -p "Enter mode [0/1/2]: " build_mode

# 输入0：本地编译
case "$build_mode" in
    0)
        echo ""
        echo "[Native Build] Starting..."
        echo ""

        # 清除并重建 build 目录
        echo "Step 1/4: Cleaning build directory..."
        if [[ -d build ]]; then
            rm -rf build
        fi
        mkdir build

        echo "Step 2/4: Running cmake..."
        cd build
        cmake ../

        echo "Step 3/4: Building..."
        cd ..
        cmake --build build

        echo "Step 4/4: Done!"
        echo ""
        echo "[Native Build] Complete. Binaries in ./build/"
        ;;
# 输入1：交叉编译+打包
    1)
        echo ""
        echo "[Cross-Compile] Starting..."
        echo ""

        # 检查环境变量 IMX6ULL_SYSROOT 是否设置
        if [[ -z "${IMX6ULL_SYSROOT:-}" ]]; then
            echo "[Error] IMX6ULL_SYSROOT environment variable is not set." >&2
            echo "Please set it to the Poky SDK sysroot path:" >&2
            echo "  export IMX6ULL_SYSROOT=/opt/fsl-imx-x11/4.1.15-2.1.0/sysroots/cortexa7hf-neon-poky-linux-gnueabi" >&2
            exit 1
        fi

        # 检查 sysroot 目录是否存在
        if [[ ! -d "$IMX6ULL_SYSROOT" ]]; then
            echo "[Error] Sysroot directory does not exist: $IMX6ULL_SYSROOT" >&2
            exit 1
        fi

        # 检查交叉编译器是否可用
        if ! command -v arm-linux-gnueabihf-g++ &>/dev/null; then
            echo "[Error] arm-linux-gnueabihf-g++ not found. Please install:" >&2
            echo "  sudo apt install gcc-7-arm-linux-gnueabihf g++-7-arm-linux-gnueabihf" >&2
            exit 1
        fi

        # 检查工具链文件是否存在
        if [[ ! -f "$script_dir/cross_compile/toolchain-imx6ull.cmake" ]]; then
            echo "[Error] toolchain-imx6ull.cmake not found." >&2
            exit 1
        fi

        # 清除并重建 build 目录
        echo "Step 1/5: Cleaning build directory..."
        if [[ -d build ]]; then
            rm -rf build
        fi
        mkdir build

        # 使用交叉编译工具链执行 cmake
        echo "Step 2/5: Running cmake with cross-compile toolchain..."
        cd build
        # 指定交叉编译工具链文件，最后的../表示cmakelists.txt文件的位置，on表示仅构建CLI
        cmake -DCMAKE_TOOLCHAIN_FILE=../cross_compile/toolchain-imx6ull.cmake \
              -DCROSS_BUILD_CLI_ONLY=ON \
              ../

        # 仅构建 vision_demo 目标（交叉编译不需要测试目标，后续需要添加gui目标）
        echo "Step 3/5: Building vision_demo..."
        cd ..
        cmake --build build --target vision_demo

        # 打包部署文件
        echo "Step 4/5: Packaging deployment archive..."
        deploy_dir="vision_deploy"
        if [[ -d "$deploy_dir" ]]; then
            rm -rf "$deploy_dir"
        fi

        # 创建打包目录结构
        mkdir -p "$deploy_dir/bin"
        mkdir -p "$deploy_dir/lib"
        mkdir -p "$deploy_dir/config"
        mkdir -p "$deploy_dir/samples"
        mkdir -p "$deploy_dir/samples_bak"

        # 拷贝所有已构建的可执行文件到 bin/
        echo "  - Copying binaries..."
        cp build/vision_demo "$deploy_dir/bin/" 2>/dev/null || {
            echo "[Error] vision_demo not found in build/ directory." >&2
            exit 1
        }

        # 定位并拷贝 libstdc++.so
        echo "  - Copying libstdc++.so.6..."
        libstdcxx_path=$(arm-linux-gnueabihf-g++ -print-file-name=libstdc++.so.6)
        if [[ -f "$libstdcxx_path" ]]; then
            # 解析符号链接，拷贝真实文件
            real_lib=$(readlink -f "$libstdcxx_path")
            cp "$real_lib" "$deploy_dir/lib/libstdc++.so.6"
        else
            echo "[Warning] Could not locate libstdc++.so.6, skipping." >&2
        fi

        # 拷贝配方文件
        echo "  - Copying recipe config..."
        cp demo_recipe.json "$deploy_dir/config/"

        # 拷贝样本图片
        echo "  - Copying sample images..."
    
        if [[ -d samples ]]; then
             cp -r samples/* "$deploy_dir/samples/"
        fi

        if [[ -d samples_bak ]]; then
            cp -r samples_bak/* "$deploy_dir/samples_bak/"
        fi

        # 打包为 tar.gz
        echo "Step 5/5: Creating vision_deploy.tar.gz..."
        tar -czf vision_deploy.tar.gz "$deploy_dir"

        # 清理临时打包目录
        rm -rf "$deploy_dir"

        echo "==========================================="
        echo " Cross-compile and packaging complete!"
        echo "==========================================="
        echo ""
        echo "Deploy to board:"
        echo "  scp vision_deploy.tar.gz root@192.168.1.8:/opt/platform/"
        echo "  scp startup.sh root@192.168.1.8:/opt/platform/"
        echo ""
        echo "Then on board:"
        echo "  cd /opt/platform && chmod +x startup.sh && ./startup.sh"
        ;;

# 输入2：交叉编译CLI+GUI+打包
    2)
        echo ""
        echo "[Cross-Compile CLI+GUI] Starting..."
        echo ""

        # 检查环境变量 IMX6ULL_SYSROOT 是否设置
        if [[ -z "${IMX6ULL_SYSROOT:-}" ]]; then
            echo "[Error] IMX6ULL_SYSROOT environment variable is not set." >&2
            echo "Please set it to the Poky SDK sysroot path:" >&2
            echo "  export IMX6ULL_SYSROOT=/opt/fsl-imx-x11/4.1.15-2.1.0/sysroots/cortexa7hf-neon-poky-linux-gnueabi" >&2
            exit 1
        fi

        # 检查 sysroot 目录是否存在
        if [[ ! -d "$IMX6ULL_SYSROOT" ]]; then
            echo "[Error] Sysroot directory does not exist: $IMX6ULL_SYSROOT" >&2
            exit 1
        fi

        # 检查交叉编译器是否可用
        if ! command -v arm-linux-gnueabihf-g++ &>/dev/null; then
            echo "[Error] arm-linux-gnueabihf-g++ not found. Please install:" >&2
            echo "  sudo apt install gcc-7-arm-linux-gnueabihf g++-7-arm-linux-gnueabihf" >&2
            exit 1
        fi

        # 检查工具链文件是否存在
        if [[ ! -f "$script_dir/cross_compile/toolchain-imx6ull.cmake" ]]; then
            echo "[Error] toolchain-imx6ull.cmake not found." >&2
            exit 1
        fi

        # 清除并重建 build 目录
        echo "Step 1/6: Cleaning build directory..."
        if [[ -d build ]]; then
            rm -rf build
        fi
        mkdir build

        # 使用交叉编译工具链执行 cmake，CROSS_BUILD_CLI_ONLY=OFF 启用 Qt5 和 GUI，debug方便用gdb
        echo "Step 2/6: Running cmake with cross-compile toolchain (CLI+GUI)..."
        cd build

        
        cmake -DCMAKE_BUILD_TYPE=Debug \
              -DCMAKE_TOOLCHAIN_FILE=../cross_compile/toolchain-imx6ull.cmake \
              -DCROSS_BUILD_CLI_ONLY=OFF \
              -DOE_QMAKE_PATH_EXTERNAL_HOST_BINS=$OE_QMAKE_PATH_EXTERNAL_HOST_BINS \
              ../

        # 构建 vision_demo 和 vision_gui 两个目标
        echo "Step 3/6: Building vision_demo and vision_gui..."
        cd ..
        cmake --build build --target vision_demo
        cmake --build build --target vision_gui

        # 打包部署文件
        echo "Step 4/6: Packaging deployment archive..."
        deploy_dir="vision_deploy"
        if [[ -d "$deploy_dir" ]]; then
            rm -rf "$deploy_dir"
        fi

        # 创建打包目录结构
        mkdir -p "$deploy_dir/bin"
        mkdir -p "$deploy_dir/lib"
        mkdir -p "$deploy_dir/config"
        mkdir -p "$deploy_dir/samples"
        mkdir -p "$deploy_dir/samples_bak"
        mkdir -p "$deploy_dir/version"
        mkdir -p "$deploy_dir/templates"

        # 拷贝已构建的可执行文件到 bin/
        echo "  - Copying binaries..."
        cp build/vision_demo "$deploy_dir/bin/" 2>/dev/null || {
            echo "[Error] vision_demo not found in build/ directory." >&2
            exit 1
        }
        cp build/vision_gui "$deploy_dir/bin/" 2>/dev/null || {
            echo "[Error] vision_gui not found in build/ directory." >&2
            exit 1
        }

        # 定位并拷贝 libstdc++.so
        echo "  - Copying libstdc++.so.6..."
        libstdcxx_path=$(arm-linux-gnueabihf-g++ -print-file-name=libstdc++.so.6)
        if [[ -f "$libstdcxx_path" ]]; then
            real_lib=$(readlink -f "$libstdcxx_path")
            cp "$real_lib" "$deploy_dir/lib/libstdc++.so.6"
        else
            echo "[Warning] Could not locate libstdc++.so.6, skipping." >&2
        fi

        # 拷贝配方文件
        echo "  - Copying recipe config..."
        cp demo_recipe.json "$deploy_dir/config/"

        # 拷贝版本文件
        echo "  - Copying version file..."
        cp version.txt "$deploy_dir/version/"

        # 拷贝样本图片
        echo "  - Copying sample images..."
    
        if [[ -d samples ]]; then
             cp -r samples/* "$deploy_dir/samples/"
        fi

        if [[ -d samples_bak ]]; then
            cp -r samples_bak/* "$deploy_dir/samples_bak/"
        fi


        # 拷贝模板图片
        echo "  - Copying template images..."
        if [[ -d py/modify_arg/templates ]]; then
            cp -r py/modify_arg/templates/* "$deploy_dir/templates/"
        else
            echo "[Warning] Template directory not found: py/modify_arg/templates" >&2
        fi


        # 打包为 tar.gz
        echo "Step 5/6: Creating vision_deploy.tar.gz..."
        tar -czf vision_deploy.tar.gz "$deploy_dir"

        # ---- OTA 升级包生成（仅当 vision_gui 已构建时） ----
        if [[ -f "build/vision_gui" ]]; then
            echo "Step 6/6: Generating OTA update package..."
            ota_dir="ota_packages"
            mkdir -p "$ota_dir"

            # 读取版本号（去除末尾换行）
            version=$(tr -d '\r\n' < version.txt)

            # 打包 OTA 升级包（包含 GUI 二进制 + 配方文件）
            tar -czf "$ota_dir/update-${version}.tar.gz" \
                -C "$deploy_dir" bin/vision_gui config/

            # 计算 SHA256，仅提取第一列（哈希值）
            sha256=$(sha256sum "$ota_dir/update-${version}.tar.gz" | awk '{print $1}')

            # 自动获取主机 IP
            host_ip=$(hostname -I 2>/dev/null | awk '{print $1}')
            if [[ -z "$host_ip" ]]; then
                host_ip="<REPLACE_WITH_HOST_IP>"
            fi

            # 生成 manifest.json
            cat > "$ota_dir/manifest.json" << MANIFEST_EOF
{
    "version": "${version}",
    "packageUrl": "http://${host_ip}:8888/update-${version}.tar.gz",
    "sha256": "${sha256}",
    "releaseNotes": "OTA update ${version}"
}
MANIFEST_EOF

            echo "  - OTA package: $ota_dir/update-${version}.tar.gz"
            echo "  - SHA256: $sha256"
            echo "  - Manifest: $ota_dir/manifest.json"
        else
            echo "[Info] vision_gui not built, skipping OTA package generation."
        fi

        # 清理临时打包目录
        rm -rf "$deploy_dir"

        echo "==========================================="
        echo " Cross-compile (CLI+GUI) and packaging complete!"
        echo "==========================================="
        echo ""
        echo "Deploy to board:"
        echo "  scp vision_deploy.tar.gz root@192.168.1.8:/opt/platform/"
        echo "  scp startup.sh root@192.168.1.8:/opt/platform/"
        echo ""
        echo "Then on board:"
        echo "  cd /opt/platform && chmod +x startup.sh && ./startup.sh"
        ;;

    *)
        echo "[Error] Invalid mode. Please enter 0, 1 or 2." >&2
        exit 1
        ;;
esac
