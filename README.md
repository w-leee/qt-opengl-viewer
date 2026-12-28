# Aether Wind · 风场监测桌面客户端

用 **C++17、Qt 6 和 OpenGL 3.3** 展示三维风场、机组指标、功率趋势和环境温湿度。Windows 客户端负责展示。独立运行的 Linux 网关负责串口采集，并通过 HTTP 提供温湿度读数。网关仓库见 [linux-edge-gateway](https://github.com/w-leee/linux-edge-gateway)。

## 数据采集与展示流程

```mermaid
flowchart TD
    A["ESP32 温湿度传感器"] -->|USB 串口| G["Linux 网关 · WSL"]
    B["Python 模拟器"] -->|伪串口 · 每秒写入| G
    G -->|HTTP JSON · 客户端每 3 秒读取| E["EnvironmentSource 校验读数和串口状态"]
    E -->|readingReceived| H["Qt 面板 · 温湿度、来源、采样时间和状态"]

    S["本地风机模拟器 · 默认每秒更新"] --> T["风机数据源 TurbineSource"]
    R["可选风机后端"] -->|HTTP JSON · 每 3 秒读取| T
    T -->|snapshotReady| D["Dashboard 按设备 ID 更新数据"]
    D --> M["Qt 面板 · 风机指标、设备列表、功率趋势"]
    D --> V["OpenGL 场景 · 风机数量和选中高亮"]
```

| 面板内容 | 默认来源 | 切换风机时 |
| --- | --- | --- |
| 环境温度、环境湿度 | Linux 网关，串口输入可来自 ESP32 或模拟器 | 继续显示同一组环境读数 |
| 功率、风速、叶轮转速、机舱温度、功率趋势 | 本地模拟的三台风机 | 切换到所选机组 |
| 三维风机 | OpenGL 生成的简化模型 | 高亮所选机组，叶轮按演示速度旋转 |

**机舱温度和环境温度来自不同数据源。** 右上角的 DEMO / API 标记对应风机数据。指标卡下方显示温湿度来源、串口状态和最后采样时间。

## 快速运行

在 Windows 安装 Qt 6、配套的 MinGW、CMake 和 VS Code 的 Microsoft C/C++ 扩展。项目使用 Qt Widgets、OpenGL、OpenGLWidgets 和 Network 模块。

1. 在 VS Code 打开 `D:\Win_workspace\qt-opengl-viewer`。本机配置使用 Qt 6.7.0 和 MinGW，安装路径不同需调整 `.vscode/` 下的路径。
2. 按 **F5**，选择 **运行风场监测演示**。即使网关离线，也可以查看模拟风机，温湿度会显示 `--`。
3. 点击右侧设备切换机组。左键拖动旋转视角，滚轮缩放，点击 **重置视角** 恢复。**暂停更新** 会暂停客户端的两路数据更新，网关继续独立采集。

## 联调温湿度网关

有 ESP32 时，在 WSL 挂载串口并按网关仓库说明启动服务。没有硬件时，使用下方的伪串口脚本。两种方式共用端口 8080，一次启动一种。

### 无硬件联调

1. 在 WSL 中准备好网关的 `edge_gateway/build/gateway` 和 `edge_gateway/config.yaml`。首次构建时，在网关的 `edge_gateway` 目录安装所需依赖后执行：

   ```bash
   cmake -S . -B build
   cmake --build build
   ```

2. 在 WSL 启动模拟器，保持终端运行。脚本每秒写入一次模拟温湿度，使用临时配置启动网关。保留现有网关目录名时可直接运行：

   ```bash
   python3 /mnt/d/Win_workspace/qt-opengl-viewer/tools/simulate_serial_gateway.py
   ```

   默认网关目录为 `~/workspace/Edge-Gateway-System/edge_gateway`。路径不同可用 `--gateway` 和 `--config` 分别指定可执行文件和配置文件。按 **Ctrl+C** 结束模拟并停止脚本启动的网关。

3. 在 Windows PowerShell 检查连通性，再按 **F5** 查看面板。

   ```powershell
   curl.exe http://127.0.0.1:8080/api/v1/environment
   ```

   当响应中 `state` 为 `ok`、`source` 为 `simulated` 时，面板应显示“模拟串口”和温湿度。模拟器每秒写入，客户端每 3 秒读取，两次查看的数值可能略有不同。

### 接口与故障排查

客户端每 3 秒读取一次 `GET http://127.0.0.1:8080/api/v1/environment`。更换网关时，在 `.vscode/launch.json` 的运行配置中设置 `"args": ["--gateway-url", "http://127.0.0.1:8080/api/v1/environment"]`，填写完整地址。

```json
{"state":"ok","serialConnected":true,"source":"simulated","sampledAt":"2026-12-28T06:42:07.403Z","temperatureC":24.3,"humidityPercent":50.4}
```

| 网关状态 | 串口连接 | 温湿度卡片 |
| --- | --- | --- |
| `ok` | 已连接 | 显示温度（°C）和相对湿度（0–100%） |
| `waiting` | 已连接，等待本次连接的首条有效数据 | `--` |
| `stale` | 已连接，至少 15 秒没有有效采样 | `--` |
| `disconnected` | 未连接 | `--` |

网关根据采样间隔判断过期。仅 `ok` 包含数值，其余状态的两个指标均为 `null`。面板将网关接收有效帧的 UTC 时间 `sampledAt` 转成本机时间，首次采样前显示“暂无有效采样”。`source` 的 `simulated`、`esp32`、`unknown` 分别显示为模拟串口、ESP32、来源未知。

- **请求失败或响应无效**时，面板清空环境指标并显示错误，自动继续轮询。先在 WSL 和 Windows 分别请求上面的地址，检查网关服务和跨系统连接。
- **旧版网关**可用 `--gateway-url http://127.0.0.1:8080/` 读取纯文本 `24.0,59.7`。此时面板会标注旧版接口，来源、采样时间和串口状态未知。

<details>
<summary>可选：接入风机 HTTP 后端（接口草案）</summary>

在 `.vscode/launch.json` 的运行配置中加入 `"args": ["--api-base", "http://localhost:9000"]`。客户端每 3 秒请求一次 `GET /api/v1/turbines`，期望 HTTP 200 和 JSON。基础地址带路径时会保留该路径前缀。风机后端和温湿度网关可以分别指定地址。

```json
{
  "turbines": [
    {
      "id": "WT-01",
      "name": "1号风机",
      "state": "running",
      "timestamp": "2026-12-23T10:15:00Z",
      "powerMw": 2.75,
      "windSpeedMs": 8.4,
      "rotorSpeedRpm": 12.2,
      "temperatureC": 36.0,
      "ratedPowerMw": 3.5
    }
  ]
}
```

示例时间仅用于说明格式，联调时请返回当前采样时间。所有字段必填，其中 `name` 不能为空，`id` 唯一且非空；`state` 为 `running`、`stopped`、`fault` 或 `unknown`；时间戳为带 `Z` 或 `+08:00` 之类偏移的 ISO 8601 字符串；数字必须有效，额定功率大于零，风速和转速非负。空数组表示当前没有设备。非法记录会使整次响应被拒绝，不会用部分数据覆盖画面。

两个 HTTP 数据源都设置了 5 秒传输超时，同一数据源会跳过尚未完成的重复请求。风机请求失败、非 200、数据格式错误或时间倒退时界面显示异常；超过 15 秒未更新（或时间超前超过 30 秒）的设备显示“数据不可用”，不会用模拟值冒充实时数据。趋势图只保留运行期间实际收到的最近 45 秒采样，最多 100 个点，不提供服务端历史查询。

当前仅展示响应中的前三台设备，场景位置为演示坐标，叶轮动画不代表真实转速，设备状态由数据源提供；没有实际告警阈值、告警确认、认证、历史接口或设备控制。这份接口是对接草案，需要根据实际风场协议、安全要求、数据质量与业务规则共同确认后才能用于真实系统。

</details>

## 项目结构与文件职责

| 文件 | 负责什么 |
| --- | --- |
| [src/main.cpp](src/main.cpp) | 配置 OpenGL、读取启动参数、选择风机数据源并创建窗口 |
| [EnvironmentSource.h](src/data/EnvironmentSource.h) / [实现](src/data/EnvironmentSource.cpp) | 读取环境快照，校验状态、来源、时间和温湿度，兼容旧版纯文本 |
| [TurbineSource.h](src/data/TurbineSource.h) / [实现](src/data/TurbineSource.cpp) | 声明风机数据源接口，提供本地模拟和 HTTP 两种实现 |
| [TurbineData.h](src/data/TurbineData.h) / [实现](src/data/TurbineData.cpp) | 定义遥测记录、设备状态和功率采样，校验 JSON |
| [Dashboard.h](src/Dashboard.h) / [实现](src/Dashboard.cpp) | 管理窗口、设备选择和历史采样，刷新指标卡与趋势图 |
| [WindScene.h](src/WindScene.h) / [实现](src/WindScene.cpp) | 管理 OpenGL 资源，绘制风机和地面，处理视角交互 |
| [tools/simulate_serial_gateway.py](tools/simulate_serial_gateway.py) | 在 WSL 创建伪串口并启动 Linux 网关 |
| [tests/data_tests.cpp](tests/data_tests.cpp) | 检查环境网关状态、数据解析和模拟风机数据源 |
| [CMakeLists.txt](CMakeLists.txt) | 配置 Qt 依赖、桌面程序和测试目标，构建结果位于 `build/` |
| `.vscode/` | `tasks.json` 配置编译，`launch.json` 配置启动和调试，`c_cpp_properties.json` 配置代码提示 |
| `.gitignore`、`AGENTS.md`、`README.md` | 分别记录 Git 忽略规则、协作约定和使用说明 |
