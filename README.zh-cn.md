<div align="center">

<img alt="LocalGen 图标" src="https://github.com/SZXC-WG/LocalGen-new/blob/master/res/img/favicon.png?raw=true" height="128" />

<h1>Local Generals.io (LocalGen)</h1>

<p><strong>基于 Qt 6 与 C++20 构建的非官方、跨平台离线版 generals.io。</strong></p>

<p>
  <a href="./README.md">English</a> | <strong>简体中文</strong>
</p>

![GitHub Created At](https://img.shields.io/github/created-at/SZXC-WG/LocalGen-new)
![GitHub Total Downloads](https://img.shields.io/github/downloads/SZXC-WG/LocalGen-new/total)
[![GitHub stars](https://img.shields.io/github/stars/SZXC-WG/LocalGen-new.svg?style=social)](https://github.com/SZXC-WG/LocalGen-new/stargazers)<br>
![GitHub last commit](https://img.shields.io/github/last-commit/SZXC-WG/LocalGen-new)
[![GitHub commit activity](https://img.shields.io/github/commit-activity/t/SZXC-WG/LocalGen-new?label=total%20commits)](https://github.com/SZXC-WG/LocalGen-new/commits)
[![GitHub contributors](https://img.shields.io/github/contributors/SZXC-WG/LocalGen-new)](https://github.com/SZXC-WG/LocalGen-new/contributors)

[![GitHub Release](https://img.shields.io/github/v/release/SZXC-WG/LocalGen-new?label=latest%20stable)](https://github.com/SZXC-WG/LocalGen-new/releases/latest)
[![GitHub Release Date](https://img.shields.io/github/release-date/SZXC-WG/LocalGen-new?label=date)](https://github.com/SZXC-WG/LocalGen-new/releases/latest)<br>
[![GitHub Pre-Release](https://img.shields.io/github/v/release/SZXC-WG/LocalGen-new?include_prereleases&label=latest%20preview)](https://github.com/SZXC-WG/LocalGen-new/releases)
[![GitHub Pre-Release Date](https://img.shields.io/github/release-date-pre/SZXC-WG/LocalGen-new?label=date)](https://github.com/SZXC-WG/LocalGen-new/releases)

[![Qt Build](https://github.com/SZXC-WG/LocalGen-new/actions/workflows/qt-build.yml/badge.svg)](https://github.com/SZXC-WG/LocalGen-new/actions/workflows/qt-build.yml)
[![CodeQL](https://github.com/SZXC-WG/LocalGen-new/actions/workflows/codeql.yml/badge.svg)](https://github.com/SZXC-WG/LocalGen-new/actions/workflows/codeql.yml)
[![Ask DeepWiki](https://deepwiki.com/badge.svg)](https://deepwiki.com/SZXC-WG/LocalGen-new)

</div>

## 项目简介

欢迎来到 **Local Generals.io（LocalGen）**——一个由社区维护的开源桌面端 [generals.io](https://generals.io) 实现，专注于离线游玩、自定义地图创作以及 AI/Bot 算法研发与对战评测。

LocalGen v6（`master` 分支）基于 **C++20** 与 **Qt 6.7+** 全新跨平台重构，支持 Windows、Linux 和 macOS（均涵盖 `x86_64` 与 `ARM64` 架构）。

### 核心特性

- **离线本地对局（2–16 人）** — 内置 10 个开箱即用的对战 Bot，既可亲自参战也可全图观战纯 Bot 混战；支持 `1x`–`1000x` 对局速度调节、实时排行榜、兵力/领地趋势分析图表（线性与对数坐标）以及局内事件与聊天面板。
- **随机地图与自定义地图** — 支持最高 `100×100` 的平衡随机地图生成，并内置 40+ 张 `.lgmp` 特色地图，涵盖山脉、城市、沼泽、沙漠、瞭望塔（Lookout）、天文台（Observatory）、中立兵力与永久照明格（Lit Tile）。
- **丰富的 Modifiers（游戏变体）** — 已支持 9 项规则变体：*Watchtower*、*Misty Veil*、*Crystal Clear*、*Fading Smog*、*Leapfrog*、*City State*、*Defenseless*、*Slippery* 与 *Silent War*。
- **对局录制与交互式回放（Replay Viewer）** — 支持将本地对局保存为紧凑的统一 `.lgr` 文件（可独立选择是否包含聊天消息与每回合移动队列）；内置 `0.5x`–`64x` 变速播放、时间轴事件标记与瞬时拖拽跳转、全图/任意玩家战争迷雾视角切换以及可点击跳转的兵力/领地趋势图。
- **内置地图编辑器（Map Creator）** — 支持可视化绘制与元数据编辑，支持打开与保存 `.lgmp` / 旧版 `.lg`，打开官方 `.json` 地图，并支持按地图名称直接从 `generals.io` 在线导入。
- **无界面命令行工具集（CLI Tools）** — 提供多线程 Bot 对战评测与回放录制（`localgen-sim`）、地图信息查看/校验/转换/生成（`localgen-map`）以及 `.lgr` 回放浏览与确定性重演校验（`localgen-replay`）。

> [!NOTE]
> LocalGen v6 目前处于活跃开发阶段（`6.0.0-dev`）。**网络/局域网联机（Web Game）**、**音效系统**以及 **Defection** 变体仍在规划中，暂未在 v6 中开放。

## 快速开始

前往 [GitHub Releases](https://github.com/SZXC-WG/LocalGen-new/releases) 下载适用于 Windows、Linux 或 macOS 的预编译发行包，解压或挂载后即可运行。

> [!IMPORTANT]
> **Linux AppImage 用户提示：** 如果 AppImage 因缺少 OpenGL 运行时库而无法启动，请先安装 `libopengl0`：
>
> ```bash
> sudo apt install libopengl0
> ```

详细的玩法规则、地形与视野机制、Modifiers 说明及键鼠快捷键，请参阅 [游戏玩法、地形与 Modifiers 指南（英文）](./docs/gameplay.md)。

## 文档导航

除本中文 README 外，项目的技术与开发文档统一以英文维护：

| 文档 | 面向读者 | 内容摘要 |
| --- | --- | --- |
| [Gameplay & Modifiers Guide](./docs/gameplay.md) | 玩家 | 核心规则、地形与视野机制、Modifiers、地图编辑器与操作快捷键 |
| [Bot Development & API Reference](./docs/bot-development.md) | Bot 开发者 | C++20 Bot 生命周期、`BasicBot` / `BoardView` 完整 API 与开发最佳实践 |
| [Built-in Bots Overview](./src/bots/README.md) | 玩家 / 开发者 | 内置 Bot 清单、作者、复杂度对比与提交流程检查表 |
| [CLI Tools Reference](./tools/README.md) | Bot 开发者 / 维护者 | `localgen-sim`、`localgen-map` 与 `localgen-replay` 命令行工具使用指南 |
| [Contributing Guide](./CONTRIBUTING.md) | 贡献者 | 分支维护策略、开发环境配置、代码规范与 PR 提交流程 |
| [Associated Files & Formats](./docs/associated-files.md) | 用户 / 开发者 | `.lgmp`/`.lg`/`.json` 地图、`.lgr` 回放格式与运行时文件说明 |
| [Commit Guidelines](./docs/commit-regulations.md) | 贡献者 | Commit 信息格式、提交类型与历史管理规范 |
| [C++ Naming & Style Conventions](./docs/naming-method.md) | 贡献者 | 命名约定与 `.clang-format` 格式规范 |

## 从源码构建

### 环境依赖

请确保以下工具已安装并位于系统 `PATH` 中：

- 支持 **C++20** 的编译器（GCC、Clang 或 MSVC）
- **Qt 6.7+**（需包含 `Widgets`、`Svg` 与 `Network` 模块）
- **CMake 3.19+**
- **Ninja 1.10+**

### 配置与编译

运行以下命令，并将 `/path/to/qt.toolchain.cmake` 替换为你本机实际的 Qt6 工具链路径（通常为 `$QT_ROOT_DIR/lib/cmake/Qt6/qt.toolchain.cmake`）：

```bash
cmake -B build -S . -G "Ninja Multi-Config" -DCMAKE_TOOLCHAIN_FILE=/path/to/qt.toolchain.cmake
cmake --build build --config Release
```

构建完成后，会在 `build/Release/` 目录下生成桌面主程序与命令行工具（并自动将 `maps/` 与 `fonts/` 拷贝至 `LocalGen-new` 可执行文件同级目录：Windows/Linux 下位于 `build/Release/`，macOS 下位于 `LocalGen-new.app/Contents/MacOS/`）：

- `LocalGen-new`（Windows 下为 `LocalGen-new.exe`，macOS 下为 `LocalGen-new.app`）——Qt 桌面主程序
- `tools/localgen-sim`、`tools/localgen-map`、`tools/localgen-replay`（Windows 下带 `.exe` 后缀）——无界面命令行工具集（详见 [CLI Tools Reference](./tools/README.md)）

### 平台打包说明

> [!NOTE]
> - **Windows：** 直接运行 `build/Release/` 下的可执行文件时，请确保 `$QT_ROOT_DIR/bin` 已加入 `PATH`。如需制作绿色便携包，请在构建完成后将 `LocalGen-new.exe`、`maps/`、`fonts/` 与 `LICENSE` 放入发布目录，并对 `LocalGen-new.exe` 执行 `windeployqt`。
> - **macOS：** 构建会生成 `build/Release/LocalGen-new.app`。如需部署 Qt 框架、清理拷贝产生的扩展元数据、执行临时签名并封装为可在 Finder 中正常启动的 DMG 映像，请运行：
>   ```bash
>   bash scripts/package-macos-dmg.sh build/Release/LocalGen-new.app LocalGen-new.dmg
>   ```
>   请避免直接使用 `macdeployqt ... -dmg`：在较新的 Qt/macOS 组合下，该命令可能在拷贝的框架中残留不合规的 Bundle 元数据，导致生成 DMG 内的应用签名失效。

## 参与贡献

无论是反馈 Bug、提出新点子、制作地图，还是提交自己编写的 Bot，我们都热烈欢迎！

- 请阅读 [贡献指南（CONTRIBUTING.md）](./CONTRIBUTING.md) 了解开发环境配置与提交流程。
- 想为 LocalGen 编写 AI Bot？请查阅 [Bot 开发与 API 参考指南](./docs/bot-development.md) 与 [内置 Bot 说明](./src/bots/README.md)。
- 参与社区讨论与协作时，请遵守 [行为准则（CODE_OF_CONDUCT.md）](./CODE_OF_CONDUCT.md)。

## 开源许可

本项目代码采用 **GNU General Public License v3.0 or later（GPL-3.0-or-later）** 协议开源，完整条款见 [LICENSE](./LICENSE)。

随项目附带的 `res/fonts/` 下的 **Quicksand** 字体独立遵循 **SIL Open Font License 1.1**（见 [res/fonts/OFL.txt](./res/fonts/OFL.txt)），不受 GPL-3.0-or-later 协议约束。

## Star History

<a href="https://www.star-history.com/?repos=szxc-wg%2Flocalgen-new&type=date&legend=top-left">
 <picture>
   <source media="(prefers-color-scheme: dark)" srcset="https://api.star-history.com/chart?repos=szxc-wg/localgen-new&type=date&theme=dark&legend=top-left" />
   <source media="(prefers-color-scheme: light)" srcset="https://api.star-history.com/chart?repos=szxc-wg/localgen-new&type=date&legend=top-left" />
   <img alt="Star History Chart" src="https://api.star-history.com/chart?repos=szxc-wg/localgen-new&type=date&legend=top-left" />
 </picture>
</a>

## 免责声明

**Local Generals.io（LocalGen）**是由 SZXC-WG 社区维护的独立、非官方开源项目，与 `generals.io` 及其原始开发者之间不存在任何隶属、背书、赞助或官方合作关系。

- **商标与权利归属：** `generals.io` 的名称、品牌标识及原在线游戏相关资产均为其各自所有者的专有商标与财产，一切权利均归原作者保留。
- **项目定位与离线范围：** LocalGen 是一款面向离线游玩、自定义地图创作、学习研究与 AI/Bot 开发的桌面端社区项目，不连接 `generals.io` 官方对局服务器，也不试图复制其专有后端服务。程序唯一可选的网络请求为地图编辑器中由用户主动触发的 `generals.io` 公开地图导入功能。
- **问题反馈：** 所有与 LocalGen 相关的缺陷反馈、使用问题或功能建议，请仅提交至本仓库的 [Issue Tracker](https://github.com/SZXC-WG/LocalGen-new/issues)，切勿联系 `generals.io` 官方支持团队。
- **合规与责任说明：** 使用 LocalGen 不会赋予用户在 `generals.io` 官方平台上的任何权利或特权。用户访问官方平台或导入公开地图时，须自行遵守 `generals.io` 的服务条款。依据 [GPL-3.0-or-later](./LICENSE) 协议，本软件按**“现状”（AS IS）**提供，不附带任何形式的担保，项目维护者不对用户使用本软件产生的后果承担责任。
