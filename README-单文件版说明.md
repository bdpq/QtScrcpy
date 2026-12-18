# QtScrcpy 4.2.1 局域网扫描版 — 构建交付说明

## 一、本次改动（源码）

为「无线」区域增加**扫描局域网**功能，自动发现已开启无线调试（adbd 监听 TCP 5555）的 Android 设备。

| 文件 | 改动 |
|---|---|
| `QtScrcpy/util/lanscanner.h` / `.cpp` | **新增** `LanScanner` 类：读取本机活跃网卡网段，用非阻塞 `QTcpSocket` 并发探测 5555 端口（默认并发 48、单连接超时 600ms），异步回报发现结果，自动去重/排序 |
| `QtScrcpy/ui/dialog.ui` | 无线区新增 `scanLanBtn`（scan LAN / stop scan），带 tooltip |
| `QtScrcpy/ui/dialog.cpp` / `.h` | 连接扫描信号槽；点击开始/停止扫描；发现设备实时回填 IP 下拉框；结束后合并进 IP 历史 |
| `QtScrcpy/CMakeLists.txt` | 纳入 lanscanner 源文件；修复两处构建问题（见下） |
| `QtScrcpy/util/winutils.cpp` | `#pragma comment(lib,"dwmapi")` 加 `_MSC_VER` 保护（MinGW 不识别） |
| `QtScrcpy/res/QtScrcpy_mingw.rc.in` | **新增**：MinGW 专用版本资源模板 |

**顺带修复的原有 bug**：CMake 里 `VERSION_RC_STR="${VERSION_MAJOR}.${VERSION_MINOR}.${VERSION_PATCH}"` 在同一次 `add_compile_definitions` 调用中变量尚未赋值，导致发布包 exe 版本字符串显示 `..`。修复后新 exe 正确显示 `4.2.1`。

### 1.1 应用管理 / 文件夹推送（第二轮新增）

| 文件 | 改动 |
|---|---|
| `QtScrcpyCore/src/adb/adbprocessimpl.cpp` / `.h`、`include/adbprocess.h`、`src/adb/adbprocess.cpp` | 新增实时输出信号 `adbOutputText` / `adbProcessOutput` |
| `QtScrcpyCore/include/embeddedres.h`、`QtScrcpyCore/src/adb/embeddedres.cpp` | **新增**：把编进 Qt 资源的 adb 三件套与 `scrcpy-server` 解包到 `%TEMP%\QtScrcpy`，返回真实路径 |
| `QtScrcpy/ui/appmanagerdialog.h` / `.cpp` | **新增**：应用列表（第三方/含系统）、APK 安装（`-r`，可勾选允许降级 `-d`）、勾选卸载（`pm uninstall --user 0`）、串行任务 + 日志 |
| `QtScrcpy/ui/folderpushdialog.h` / `.cpp` | **新增**：单文件推送 / 文件夹递归推送两种模式，进度条 + 可取消；同名文件（或目录）冲突三选一（覆盖或合并 / 旧文件加时间戳 / 取消）。因该版本 adb 在管道下不输出 `[ NN%]`，改为逐文件 push 并按字节算进度、每秒轮询远端文件大小做文件内插值。远端目标默认 `/sdcard/Download/` |
| `QtScrcpy/ui/dialog.cpp` / `.h` | 主界面 USB 区新增一行四个工具按钮（push file / push folder / install APK / app manager），紧跟 “install sndcpy / 开始音频 / 停止音频” 之下，无分组框标题；无线连接改交互（端口空回落 5555、失败明确提示、Wi-Fi 掉线自动 `adb connect` 重连，最多 20 次）；`adb not found` 给出可操作提示 |
| `QtScrcpy/util/config.cpp` | 推送远端默认目录 `PushFilePath` 由 `/sdcard/` 改为 `/sdcard/Download/`，旧配置里的 `/sdcard/` 自动视作新默认 |
| `QtScrcpy/res/res.qrc`、`res/adb/{adb.exe,AdbWinApi.dll,AdbWinUsbApi.dll,scrcpy-server}` | adb 三件套与 server 编进资源，供单文件版自解包 |

### 1.2 代码审查修复（2026-12-18）

| 文件 | 修复 |
|---|---|
| `QtScrcpy/main.cpp` | Qt 警告日志前缀 `[warring] ` → `[warning] `（拼写错误） |
| `QtScrcpy/util/lanscanner.cpp` | `buildTargets` 网段过大回退分支的注释与实现不符，修正为「只扫描本机 IP」 |
| `QtScrcpy/ui/appmanagerdialog.h`、`ui/dialog.cpp` | 修复「应用管理」打开后列表空白：将 `refreshPackages()` 提升为 public slot，主界面点击 app manager 时打开即自动加载应用列表 |
| `QtScrcpy/ui/folderpushdialog.h` / `.cpp` | 修复进度探测无超时：新增 `QElapsedTimer`，`stat` 探测超过 5 秒未完成则强杀探测进程，避免进度条永久停滞 |

以上改动已用 MinGW 工具链增量编译通过（`-Werror` 无警告），并已重新打包进单文件版。

## 二、编译环境（安装在 E 盘）

- Qt 5.15.2 `mingw81_64`：`E:\QtEnv\5.15.2\mingw81_64`
- MinGW-w64 11.2.0：`E:\QtEnv\Tools\mingw1120_64`
- CMake 4.4.4：`E:\luna\CMake\cmake-4.4.4-windows-x86_64\bin`
- aqtinstall：已装（Python pip），用于下载 Qt/MinGW

因本机无管理员权限，无法安装 MSVC（VS Build Tools），故采用 MinGW 工具链。功能等价，但产物依赖 MinGW 运行库（`libgcc_s_seh-1.dll` / `libstdc++-6.dll` / `libwinpthread-1.dll`，已随包附带）。

编译：直接双击项目根目录的 **`build.bat`**（自动配置 + 编译，产物落到 `output/x64/Release/`）。

`build.bat` 内部做的事等价于：
```bat
cmake -S . -B build-mingw -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release ^
      -DCMAKE_PREFIX_PATH=E:/QtEnv/5.15.2/mingw81_64
cmake --build build-mingw --parallel 4
```
首次跑会先 configure（约 20 秒）再全量编译（约 3 分钟，100% 满核 4 线程）；`build-mingw/CMakeCache.txt` 已存在时只做增量编译。想换构建目录：`build.bat D:\some\dir`。

### 应用图标

| 用途 | 文件 | 说明 |
|---|---|---|
| exe 文件图标 / 任务栏 / 资源管理器 | `QtScrcpy/res/QtScrcpy.ico` | 7 种尺寸（16/24/32/48/64/128/256），由 `res/QtScrcpy_mingw.rc.in` 编译进 exe |
| 窗口左上角 / 托盘 | `QtScrcpy/res/image/tray/logo.png` | 256×256 透明 PNG，经 `res.qrc` 编进资源，`main.cpp` 里 `setWindowIcon(":/image/tray/logo.png")` |

当前用的是蓝色六边形描边图标（来自 `Quickmirror/…/assets/app_icon.ico`）。原始图标已备份为 `backup/QtScrcpy.ico.orig` 与 `backup/logo.png.orig`，想换回来直接覆盖回去再编译即可。

## 三、产物

- **可运行目录（解包形态）**：`output/x64/Release/`（windeployqt + 手动补依赖，实测可启动）
- **单文件版（唯一交付形态）**：`output/QtScrcpy-v4.2.1-LANScan.exe`
  - 体积 24.32 MB（25,501,823 字节），版本信息 4.2.1，图标为蓝色六边形
  - Enigma Virtual Box 11.30 封装，31 个虚拟文件 / 9 个子目录，压缩开启
  - adb 三件套与 `scrcpy-server` **不再作为虚拟文件**，而是编进 exe 资源，启动时自动解包到 `%TEMP%\QtScrcpy`
  - 双击直接运行，无需解压目录、无需附带 DLL，也**不再需要外部 adb.exe**

> 旧的 7-Zip SFX 自解压版（`QtScrcpy-v4.2.1-LANScan-portable.exe`）已废弃并删除，只保留 Enigma 单文件版。

## 四、Enigma 封装说明

项目文件：`output/QtScrcpy-v4.2.1-LANScan.evb`（UTF-16，31 个虚拟文件）
关键选项：

| 选项 | 值 | 原因 |
|---|---|---|
| `MapExecutableWithTemporaryFile` | true | 让程序以临时映射目录为程序目录运行 |
| `AllowRunningOfVirtualExeFiles` | **false** | adb 现在是真实文件，不再需要从虚拟树启动 exe |
| `ShareVirtualSystem` | **false** | **必须关闭**：开启时 Enigma 会 hook `CreateProcess`，Qt 的 `QProcess::start()` 会陷入死循环——实测进程 CPU 占满、窗口不出现（用日志探针定位到 `execute: before start` 之后不再返回）。关闭后子进程照常启动，主程序读写自己的虚拟文件不受影响 |
| `CompressFiles` | true | 压缩虚拟文件 |

相关代码：`qsc::materializeEmbeddedFile()`（`QtScrcpyCore/src/adb/embeddedres.cpp`）负责把 `:/adb/adb.exe`、两个 adb DLL、`:/adb/scrcpy-server` 解到 `%TEMP%\QtScrcpy`；`AdbProcessImpl::getAdbPath()` 的候选顺序为 环境变量 `QTSCRCPY_ADB_PATH` → 配置项 `AdbPath` → 程序目录 → 上级目录 → 内嵌解包 → `%TEMP%\QtScrcpy` → 系统 PATH，全部落空时用 `qWarning` 打印已尝试路径，界面提示去高级配置指定 adb 或把 adb.exe 放到程序目录。

重新生成项目文件（`x64/Release/` 内容变动后执行）：
```
python output/gen_evb.py
```

打包方式：
```bat
:: 双击 output/一键打包Enigma.bat（优先走控制台，失败自动切图形界面）
:: 或图形界面 enigmavb.exe → 打开 .evb → 点 Process
```

### 本机实测记录（2026-12-16）

- **控制台版在本机不可用**：`enigmavbconsole.exe` 100% CPU 空转卡在 `Starting processing of the file`。已用最小工程 + 系统 `notepad.exe` 复现，与本项目无关；换可写目录、换 TEMP 盘、去掉参数均无效 → 用图形界面。
- **图形界面版正常**：载入 `.evb` 后点击 Process，约 40 秒完成（日志 `File successfully saved to ...`）。
- **启动验证通过**：干净目录（只有 exe，无任何 adb）双击启动 → 窗口标题 `QtScrcpy`、CPU 空闲；`%TEMP%\QtScrcpy` 自动出现 `adb.exe` / `AdbWinApi.dll` / `AdbWinUsbApi.dll`。
- **注意启动方式**：从受管终端（会向子进程注入 `aiep_sbox.dll` 的 agent 沙箱 shell）直接启动，Enigma 运行时钩子会受干扰，表现为「进程存在、CPU 占满、窗口不显示」。这是启动环境问题，不是产物问题——用桌面图标或资源管理器双击即可。

### 已知限制

- 单文件版的程序目录是临时映射目录，`config/config.ini` 写在临时目录里，**退出后配置不保留**（每次启动回到默认值）。若需要配置持久化，用解包形态 `output/x64/Release/` 运行，或在 Enigma 里额外配置 Storage 把 config 目录重定向到真实路径。
- 首次启动会在 `%TEMP%\QtScrcpy` 落约 6.8 MB 的 adb 与 server 文件，属正常行为。

## 无线投屏锁屏/解锁断开的根因（2026-12-16 实测）

### 新增诊断日志

源码新增 `qsc::diagLog(tag, msg)`（`QtScrcpyCore/include/diaglog.h`、`src/common/diaglog.cpp`），启动时清空并写
`%TEMP%\QtScrcpy\qtsc_diag.log`，行格式 `[HH:mm:ss.zzz][T线程][标签] 内容`，线程安全。

打点位置：`ADB`（命令行、进程启动/结束含 exitCode/stderr、QProcess 错误、stdout/stderr 每个 chunk）、
`POLL`（每 5 秒 `adb devices` 的序列号列表）、`SERVER`（启动参数、video/control socket 连接、超时、`onWorkProcessResult`、服务端进程退出）、
`SOCKET`（socket 错误与断开）、`DEMUX`（socket 读取失败、每 120 包心跳 `stream alive`、`stream ended`）、
`DEVICE`（`serverStarted`、`DISCONNECT reason=...`、`disconnectDevice()`）、`UI`（投屏窗口关闭）。

### 复现与判定

无线 `192.168.5.104:5555`、手机不插线、点「启动服务」后按电源键锁屏，断开瞬间日志（节选）：

```
[22:37:21.650][T5c14][SOCKET] video socket waitForReadyRead failed: error=1 (The remote host closed the connection)
[22:37:21.650][T21ec][SOCKET] control socket error 1: The remote host closed the connection
[22:37:21.651][T5c14][DEMUX] stream ended: recvPacket failed after 72 packet(s)
[22:37:21.655][T21ec][DEVICE] DISCONNECT reason=video_stream_eof
[22:37:21.769][T21ec][SERVER] server process exited while running (result=2) -> emit serverStoped
[22:37:21.770][T21ec][ADB] process finished: ... app_process ... | exitCode=0 | exitStatus=NormalExit | stderr=
```

同一时刻 `adb devices` 仍返回 `192.168.5.104:5555  device`，`POLL` 后续轮询也未断。

**结论**：断开不是 adb 掉线、不是 Wi-Fi 断链，而是**手机端 scrcpy server 进程在屏幕熄灭后正常退出（exit 0、stderr 空）**，
它主动关掉 video/control 两个 socket，PC 端读到 EOF，于是关掉投屏窗口。

### 对照实验（绕开 QtScrcpy，脚本以 `adb reverse` 直连服务端）

| 条件 | 锁屏后表现 | 服务端进程 |
| --- | --- | --- |
| 默认（无 `stay_awake`） | 1～12 秒内视频 socket EOF | `rc=0`，日志停在 `DisplayMonitor: onDisplayConfigurationChanged(...)` |
| `stay_awake=true` | 30 秒以上无 EOF，可继续出帧 | 存活，未退出 |
| 设备端另起 `adb shell sleep 90` 后锁屏 | 全程存活 | 排除「ROM 锁屏杀光 adb shell 子进程」 |

也就是说：屏幕熄灭 → 采集链路被回收 → 服务端正常收尾退出；这与「USB 插着时锁屏不断」一致——插电时休眠等级更浅，采集面不被立即回收。

### 对策

1. **立即可用**：主界面右下勾选「保持唤醒」（启动参数加 `stay_awake=true`）后再「启动服务」，上表 A/B/A 已实测有效。
2. 若要「必须锁屏还继续投屏」，需要服务端在屏幕关闭时保持采集会话；当前内置 `scrcpy-server 4.1` 不具备该行为，
   后续可考虑换更新的服务端 jar，或改为锁屏时自动重启服务（并先唤醒屏幕）。
3. 排障时优先看 `%TEMP%\QtScrcpy\qtsc_diag.log`：`DISCONNECT reason=video_stream_eof` 表示手机端断开，
   `reason=server_process_stopped` 表示服务端进程结束，`POLL` 里序列号消失才是 adb/Wi-Fi 掉线。
