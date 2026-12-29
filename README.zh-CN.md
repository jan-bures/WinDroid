<p align="center">
  <img src="assets/icon.svg" alt="WinDroid 图标：蓝底上的四块白色方格" width="96" height="96">
</p>

<h1 align="center">WinDroid Lab</h1>

<p align="center">
  在普通的安卓应用里，直接运行未经改动的 Windows 10 Mobile。<br>
  不需要 root，不用虚拟机，ARM64 代码直接在处理器上运行。
</p>

<p align="center">
  <a href="README.md">English</a> ·
  <b>简体中文</b> ·
  <a href="docs/building.md">构建</a> ·
  <a href="KNOWN-ISSUES.md">已知问题</a> ·
  <a href="CHANGELOG.md">更新记录</a>
</p>

---

WinDroid 在安卓手机上启动 ARM64 版的 Windows 10 Mobile（版本 10.0.15254）：从第一个系统服务，到“开始”屏幕、设置和应用。
微软的程序原样运行，直接跑在手机的处理器上。被替换的只有它们下面的那一层：一个用户态的 NT 内核，
由 [PocketNT](https://github.com/everettjf/PocketNT) 派生而来，在应用的沙盒里回答它们的系统调用。

> **[WinDroid](https://github.com/WindySha/WinDroid) 的独立测试分支。** 演示及功能列表来自上游，本分支尚未启动 Windows。见[兼容性进度](docs/fork-roadmap.md)。
> 可按需下载固定版本且经过校验的上游镜像，或导入您有权使用的本地 windows.w10p 文件。本分支不包含或托管 Windows 文件，APK 更新暂时手动安装。
>
> **感谢 Everett 的 [PocketNT](https://github.com/everettjf/PocketNT)。** WinDroid 的内核是它的修改版，没有 PocketNT 就没有 WinDroid。

## 演示

<p align="center">
  <a href="https://www.youtube.com/watch?v=oISihAvO2KA">
    <img src="assets/demo.jpg" alt="视频：Windows 10 Mobile 在安卓应用里启动，然后是开始屏幕、设置和应用" width="600">
  </a>
</p>

<p align="center">
  <a href="https://www.youtube.com/watch?v=oISihAvO2KA">在 YouTube 上观看视频</a> · 在 Android 16 虚拟机上录制
</p>

| 开始屏幕 | 所有应用 | 设置 |
| --- | --- | --- |
| <img src="assets/start.jpg" alt="带磁贴的开始屏幕" width="240"> | <img src="assets/apps.jpg" alt="所有应用的列表" width="240"> | <img src="assets/settings.jpg" alt="Windows 的设置" width="240"> |

| 文件资源管理器 | 照片+ | 计算器+ |
| --- | --- | --- |
| <img src="assets/explorer.jpg" alt="文件资源管理器" width="240"> | <img src="assets/photos.jpg" alt="本项目的照片应用" width="240"> | <img src="assets/calculator.jpg" alt="本项目的计算器" width="240"> |

## 能用什么

| 方面 | 现状 |
| --- | --- |
| **系统** | 系统服务、账户、`lsass`、COM 与 RPC、首次设置向导；微软自己的外壳：开始屏幕、应用列表、任务切换器、触摸键盘；英文和简体中文 |
| **内置与预装商店应用** | 大多数系统内置应用和预装的微软商店应用均已支持直接打开运行：设置、文件资源管理器、存储、Cortana、闹钟和时钟、计算器、照片、Word、Excel、PowerPoint、OneNote、Outlook 邮件和日历、Groove 音乐、电影和电视、地图、消息、人脉、电话（虚拟无 SIM 线路）、语音录音机、电子钱包、Xbox、View 3D Preview、提示、Skype、天气、资讯、财经、应用商店等；预装占位版（stub）应用会在首次开机配置时自动升级为完整离线包 |
| **本项目的应用** | 计算器+、照片+、记事本+、时钟+、相机+、浏览器+：[`apps/`](apps) 里的轻量原生 ARM64 配套应用 |
| **你自己的应用** | ARM64 和 ARM32 的安装包（`.appx`）：在 Windows 里打开开发者模式后，从文件资源管理器安装 |
| **ARM32 程序** | 通过指令翻译运行（[dynarmic](kernel/third_party/dynarmic)），只有这一种情况会翻译指令 |
| **图形** | 微软的合成器和 Direct3D，用它自带的软件渲染（WARP）；开始屏幕可以改由手机显卡经 Vulkan 绘制，默认关闭 |
| **手机功能** | 触摸、按键、网络、声音、相机、电量、时区；Windows 的文件夹会出现在安卓的“文件”应用里 |
| **镜像与更新** | 校验上游系统镜像下载、本地导入，手动安装 APK 更新 |
| **运行** | 切到后台继续运行，从通知里正常关机 |

**不能用的：** 微软已停止服务的 Windows 10 Mobile 在线功能（如登录微软账号、从应用商店在线下载新应用、OneDrive 云同步等依赖已下线服务器的功能）。
电话、短信、蓝牙和 NFC 不在目标之内。完整列表见 [KNOWN-ISSUES.md](KNOWN-ISSUES.md)（英文）。

## 原理

Windows 10 Mobile 和安卓手机同为 arm64 架构，所以只需要替换内核。

- **真实的进程。** 每个 Windows 进程都是应用沙盒里的一个 Linux 进程，它们共用的内核状态放在共享内存里。
- **系统调用。** Windows 代码里的每条 `svc` 指令会触发一个信号，由同一进程内的内核回答。调用号从 Windows 自己的 DLL 里读取。
- **微软的外壳。** 这个系统的状态栏、导航栏和开始屏幕都属于 `dwm.exe`，所以它原样运行。
- **设备。** 手机的屏幕、触摸、扬声器、相机和电池，以 Windows 自己的设备的形式交给它。

详细设计见 [docs/DESIGN.zh-CN.md](docs/DESIGN.zh-CN.md) 和 [docs/research](docs/research)（中文版是其中的 `*.zh-CN.md`），概览见 [docs/architecture.md](docs/architecture.md)（英文）。

## 要求

| | |
| --- | --- |
| **手机** | arm64，Android 12 或更高 |
| **内存页** | 4 KB。16 KB 内存页的手机不能运行 Windows，应用启动时会说明 |
| **剩余空间** | 约 4–5 GB：Windows 解包后占约 2.6 GB，下载和解包期间 `windows.w10p` 镜像包另占约 0.65 GB |
| **安卓的一项设置** | 开发者选项里的“停止限制子进程”。应用会带你过去；不打开也能用，只是同时能开的应用少一些 |
| **Windows 镜像** | 已获授权的本地 Windows 10 Mobile 10.0.15254 ARM64 镜像 |

## 开始使用

1. 参阅[构建与签名说明](docs/building.md)，自行构建或使用临时测试版。
2. 打开 WinDroid Lab，无需卸载上游应用。
3. 选择您有权使用的本地 windows.w10p 文件。
4. 等待一到三分钟让 Windows 启动并完成首次初始化（语言、地区和微软许可条款）；首次配置完成后，`W10MApps` 会自动安装本项目配套应用，并将预装商店占位应用升级为完整版。

操作和普通手机一样。屏幕底部是返回、开始、搜索三个键，长按返回键显示打开的应用。安卓通知里的“关机”会正常关闭 Windows。

## 安全

Windows 10 Mobile 已经多年没有安全更新。它的程序只有这个安卓应用的权限，但在 Windows 内部，它自己的权限边界只实现了一部分。
不要用它登录账号、输入密码，或打开不信任的网页。见 [SECURITY.md](SECURITY.md)（英文）。

## 仓库结构

| 目录 | 内容 | 语言 |
| --- | --- | --- |
| [`kernel/`](kernel) | 用户态 NT 内核，图形、声音、相机、Wi-Fi 的驱动，以及测试 | C++、C |
| [`app/`](app) | 安卓应用 | Kotlin |
| [`crates/`](crates) | `w10m-image` 组装系统盘，`w10m-pack` 打包和解包，以及屏幕、声音、相机的本机部分 | Rust |
| [`apps/`](apps) | 本项目运行在 Windows 里的程序 | C++ |
| [`provision/`](provision) | 记录首次启动的工具 | C、shell |
| [`scripts/`](scripts) | 镜像构建与发布、签名、检查 | shell |

## 致谢

- [PocketNT](https://github.com/everettjf/PocketNT)（作者 Everett）：`kernel/` 是它的修改版。没有它就没有 WinDroid。
- [iDroid](https://github.com/tiann/iDroid)：用同样的办法在安卓上运行 iOS，本项目的思路和工程配置都参考了它。
- [dynarmic](https://github.com/Vita3K/dynarmic) 及其依赖（ARM32 代码），[zlib](https://zlib.net) 和 [liblzma](https://tukaani.org/xz/)（打包）。各自的协议见 [THIRD-PARTY.md](THIRD-PARTY.md)。

## 法律说明

本仓库和 APK 不含微软的代码和文件。Windows 是微软的软件，适用微软的许可条款：你是否有权使用这些文件、是否遵守这些条款，
由你自己负责。

WinDroid 是独立项目，与微软、谷歌没有关系，也没有得到它们的认可。Windows 是微软公司的商标，Android 是 Google LLC 的商标。

## 开源协议

[GNU 通用公共许可证第 3 版](LICENSE)，与内核所派生的 PocketNT 相同。发布基于 WinDroid 的作品时，必须使用同一协议并提供源代码。
第三方代码保留各自的协议（[THIRD-PARTY.md](THIRD-PARTY.md)）。
