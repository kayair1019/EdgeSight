#!/usr/bin/env bash
# setup_ota_server.sh - 一键部署 Nginx OTA 文件服务端
#
# 功能：安装 Nginx、拷贝配置、创建 ota_packages 目录、启动服务
# 用法：sudo bash setup_ota_server.sh [--ota-dir /path/to/ota_packages]
# 作者：不甘心的咸鱼--闲鱼/不搭(414192836)--小红书
# 闲鱼号：tb43915564
# 修改日期：2026/7/4
# 项目已申请版权，请勿倒卖！

set -euo pipefail

# 默认 OTA 目录为项目根目录下的 ota_packages/
script_dir="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
# 向上两级得到根目录
project_dir="$(dirname "$(dirname "$script_dir")")"
OTA_DIR="${project_dir}/ota_packages"

# 解析参数
# #$表示参数个数，gt表示大于0，则执行
while [[ $# -gt 0 ]]; do
    # $1表示第2个参数如果是--ota-dir，则执行，shift表示左移
    case "$1" in
        --ota-dir) OTA_DIR="$2"; shift 2 ;;
        *) echo "Unknown option: $1"; exit 1 ;;
    esac
done

echo "==========================================="
echo " OTA Server Setup (Nginx)"
echo "==========================================="
echo ""
echo "OTA packages directory: ${OTA_DIR}"
echo ""

# Step 1: 安装 Nginx，如果未安装就安装
if ! command -v nginx &>/dev/null; then
    echo "Step 1/4: Installing Nginx..."
    apt-get update -qq && apt-get install -y -qq nginx
else
    echo "Step 1/4: Nginx already installed, skipping."
fi

# Step 2: 创建 OTA 目录
if [[ ! -d "$OTA_DIR" ]]; then
    echo "Step 2/4: Creating OTA packages directory..."
    mkdir -p "$OTA_DIR"
else
    echo "Step 2/4: OTA directory already exists, skipping."
fi

# 创建配方上传子目录并赋予 Nginx 写权限
if [[ ! -d "$OTA_DIR/ota/recipes/" ]]; then
    echo "  - Creating recipes upload directory..."
    mkdir -p "$OTA_DIR/ota/recipes/"
else
    echo "  - Recipes upload directory already exists, skipping."
fi
chown www-data:www-data "$OTA_DIR/ota/recipes/"

# 创建csv上传子目录并赋予写
if [[ ! -d "$OTA_DIR/ota/csv/" ]]; then
    echo "  - Creating csv upload directory..."
    mkdir -p "$OTA_DIR/ota/csv/"
else
    echo "  - csv upload directory already exists, skipping."
fi
chown www-data:www-data "$OTA_DIR/ota/csv/"

# 创建图片上传子目录并赋予写权限
if [[ ! -d "$OTA_DIR/ota/picture/" ]]; then
    echo "  - Creating picture upload directory..."
    mkdir -p "$OTA_DIR/ota/picture/"
else
    echo "  - picture upload directory already exists, skipping."
fi
chown www-data:www-data "$OTA_DIR/ota/picture/"


# Step 3: 部署 Nginx 配置（替换占位符__OTA_PACKAGES_DIR__为实际路径）
# 替换完成后，输出到/etc/nginx/sites-available/ota-server
echo "Step 3/4: Deploying Nginx configuration..."

# 清理 sites-enabled 下的损坏软链接
find /etc/nginx/sites-enabled/ -xtype l -delete 2>/dev/null

sed "s|__OTA_PACKAGES_DIR__|${OTA_DIR}|g" \
    "${script_dir}/ota-server.conf" \
    > /etc/nginx/sites-available/ota-server

# 创建软链接（如果不存在）
if [[ ! -L /etc/nginx/sites-enabled/ota-server ]]; then
    ln -s /etc/nginx/sites-available/ota-server /etc/nginx/sites-enabled/ota-server
fi

# 检查配置语法
echo "  - Checking Nginx configuration..."

nginx -t

# Step 4: 启动/重启 Nginx
echo "Step 4/4: Starting Nginx..."
systemctl restart nginx

echo ""
echo "==========================================="
echo " OTA Server is ready!"
echo "==========================================="
echo ""
echo "  URL:   http://$(hostname -I | awk '{print $1}'):8888/"
echo "  Dir:   ${OTA_DIR}"
echo "  Logs:  /var/log/nginx/ota-access.log"
echo ""
echo "View download logs:"
echo "  tail -f /var/log/nginx/ota-access.log"
