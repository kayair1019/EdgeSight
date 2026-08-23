# i.MX6ULL 视觉检测终端

一个面向 i.MX6ULL 边缘设备的 C++17 视觉检测项目。项目提供命令行程序和 Qt5 图形界面，可使用 OpenCV 对单张图片、图片目录或 V4L2 摄像头画面执行规则检测，并将检测记录保存到 SQLite 数据库。

## 主要功能

- 支持灰度均值、模板匹配、颜色面积、边缘轮廓和位置偏移检测规则
- 使用 JSON 配方配置产品、ROI、阈值、图片保存策略及检查点
- 支持单图和目录批量检测，检测结果为 OK、NG 或执行错误
- 使用 SQLite 保存检测记录，支持按结果、产品和时间范围查询
- 支持将查询结果导出为 CSV
- 提供 Qt5 触摸式 GUI、V4L2 摄像头预览、历史记录及运行日志页面
- 支持 Ubuntu 本机构建和 i.MX6ULL 交叉编译
- 支持生成板端部署包及 GUI OTA 升级包

## 技术栈

- C++17 / CMake 3.10+
- OpenCV（`core`、`imgproc`、`imgcodecs`、`videoio`）
- Qt5 Core / Widgets（GUI 构建需要）
- SQLite3
- V4L2
- nlohmann/json（已包含在 `include/`）

## 项目结构

```text
.
├── CMakeLists.txt              # CMake 构建入口
├── cross_compile/              # i.MX6ULL 工具链和 OpenCV 查找模块
├── demo_recipe.json            # 默认检测配方
├── deploy/nginx/               # OTA 文件服务器配置和部署脚本
├── include/nlohmann/           # JSON 头文件
├── py/                         # 样本生成、参数标定辅助脚本
├── samples/                    # OK/NG 示例图片
├── samples_bak/                # 备用示例图片
├── src/
│   ├── application/            # 配方、检测、历史记录和健康检查服务
│   ├── camera/                 # V4L2 摄像头访问
│   ├── cli_handlers/           # CLI 命令处理
│   ├── core/                   # 配方解析、检测引擎及规则实现
│   ├── data/                   # SQLite、CSV、图片和日志
│   ├── io/                     # 板端 IO 联动
│   ├── system/                 # OTA、健康监控及启动服务
│   └── ui/                     # Qt5 图形界面
├── rebuild.sh                  # 交互式构建和打包脚本
├── startup.sh                  # 主机/板端交互式启动脚本
└── version.txt                 # OTA 版本号
```

## 环境准备

### Ubuntu 本机构建

以 Ubuntu/Debian 为例，安装编译工具和开发库：

```bash
sudo apt update
sudo apt install -y \
  build-essential cmake pkg-config \
  libopencv-dev libsqlite3-dev \
  qtbase5-dev
```

需要使用摄像头时，请确认设备节点存在并且当前用户有访问权限：

```bash
ls -l /dev/video*
```

### i.MX6ULL 交叉编译

交叉编译需要：

- `arm-linux-gnueabihf-gcc` 和 `arm-linux-gnueabihf-g++`
- 包含 ARM 版 OpenCV、SQLite3 的 Poky SDK sysroot
- 构建 GUI 时，sysroot 中还需要 Qt5，并正确设置 Qt SDK 的主机工具路径

设置 sysroot，例如：

```bash
export IMX6ULL_SYSROOT=/opt/fsl-imx-x11/4.1.15-2.1.0/sysroots/cortexa7hf-neon-poky-linux-gnueabi
```

GUI 交叉编译还会读取 `OE_QMAKE_PATH_EXTERNAL_HOST_BINS`。通常应先执行 SDK 提供的环境初始化脚本，由 SDK 自动设置该变量及相关编译环境。

## 构建

### 使用构建脚本

必须在项目根目录运行：

```bash
chmod +x rebuild.sh startup.sh
./rebuild.sh
```

脚本提供三种模式：

| 模式 | 构建内容 | 输出 |
| --- | --- | --- |
| `0` | Ubuntu x86 完整构建（CLI + GUI） | `build/vision_demo`、`build/vision_gui` |
| `1` | i.MX6ULL CLI 交叉编译 | `vision_deploy.tar.gz` |
| `2` | i.MX6ULL CLI + GUI 交叉编译 | 部署包及 `ota_packages/` 下的 OTA 文件 |

`rebuild.sh` 会重新创建 `build/`，请勿在该目录保存手工文件。

### 手动本机构建

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
```

如本机只需构建 CLI，可跳过 Qt5 GUI：

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCROSS_BUILD_CLI_ONLY=ON
cmake --build build --target vision_demo -j"$(nproc)"
```

## 使用方法

可以运行交互式启动脚本：

```bash
./startup.sh
```

也可以直接调用命令行程序。

### 执行检测

检测单张图片：

```bash
./build/vision_demo detect samples/ok/001.jpg --recipe demo_recipe.json
```

批量检测目录，并覆盖数据库、操作员、首个检查点 ROI 和阈值：

```bash
./build/vision_demo detect samples/ok \
  --db vision_records.db \
  --operator operator01 \
  --roi 165,116,317,89 \
  --threshold 176.4
```

未传入 `--recipe` 时，程序优先使用当前工作目录中的 `demo_recipe.json`。未传入 `--db` 时，默认使用 `vision_records.db`。

### 查询记录

```bash
./build/vision_demo query \
  --db vision_records.db \
  --result ng \
  --product LABEL_DEMO \
  --start-time "2026-08-01 00:00:00" \
  --end-time "2026-08-31 23:59:59" \
  --limit 100
```

所有过滤条件均可省略。

### 导出 CSV

```bash
./build/vision_demo export report.csv --db vision_records.db --result ng
```

导出参数只接受文件名，不接受带目录的路径；文件会写入当前工作目录的 `csv/report.csv`。

### 启动 GUI

```bash
export VISION_RECIPE_PATH=./demo_recipe.json
export VISION_CAMERA_INDEX=0
./build/vision_gui
```

`VISION_CAMERA_INDEX=0` 对应 `/dev/video0`。板端摄像头如果位于 `/dev/video2`，将其设置为 `2`。

CLI 返回码：`0` 表示 OK，`1` 表示 NG，`2` 表示执行错误。脚本或产线控制程序应区分 NG 与程序故障。

## 配方说明

默认配方为 `demo_recipe.json`，主要字段如下：

| 字段 | 说明 |
| --- | --- |
| `productCode` | 产品编码 |
| `recipeVersion` | 配方版本 |
| `imageSave.policy` | 图片保存策略，如 `ng_only` |
| `imageSave.sampleInterval` | 采样保存间隔 |
| `imageSave.rootDir` | 检测图片保存根目录 |
| `checkpoints[].ruleType` | 检测规则类型 |
| `checkpoints[].roi` | 检测区域 `x/y/width/height` |
| `checkpoints[].threshold` | 当前规则判定阈值 |
| `checkpoints[].params` | 规则专用参数 |

模板匹配规则中的 `template_path` 按程序运行时的工作目录解析。部署前请确保对应模板文件被放入配方指定的位置。

## 板端部署

交叉编译完成后，将部署包和启动脚本复制到设备：

```bash
scp vision_deploy.tar.gz root@192.168.1.8:/opt/platform/
scp startup.sh root@192.168.1.8:/opt/platform/
```

在设备上执行：

```bash
cd /opt/platform
chmod +x startup.sh
./startup.sh
```

`startup.sh` 会识别 ARM 架构、解压部署包、设置本地动态库搜索路径，并提供检测、查询、导出和 GUI 启动选项。

板端开机启动脚本位于 `src/system/daemon/vision-gui`，目标系统使用 SysVinit/BusyBox init 时可按脚本头部说明安装。该脚本默认将应用部署在 `/opt/platform`，并使用 Linux framebuffer 显示 Qt 界面。

## OTA 文件服务

模式 `2` 会根据 `version.txt` 生成 OTA 包和 `manifest.json`。项目提供 Nginx 配置脚本：

```bash
sudo bash deploy/nginx/setup_ota_server.sh
```

脚本会安装或配置 Nginx，并创建配方、CSV 和图片上传目录。执行前请检查 `deploy/nginx/ota-server.conf`、服务器 IP、端口和目录权限是否符合部署环境。

## 运行时文件

程序默认在当前工作目录生成以下内容，这些文件已加入 `.gitignore`：

- `vision_records.db`：SQLite 检测数据库
- `captures/`：配方默认的检测图片目录
- `csv/`：CSV 导出目录
- `test.txt`：运行日志
- `vision_deploy.tar.gz`、`ota_packages/`：构建和 OTA 产物

如修改 `imageSave.rootDir`，请根据实际目录同步更新 `.gitignore` 或将运行数据放在项目目录之外。
