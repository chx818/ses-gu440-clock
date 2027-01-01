# ses-gu440-clock — SES-imagotag Vusion 2.2 (GU440) 时钟固件

[![License: GPL-3.0](https://img.shields.io/badge/License-GPL--3.0-blue.svg)](LICENSE)
[![MCU: CC2510F32](https://img.shields.io/badge/CC2510F32-Ready-brightgreen.svg)](#硬件支持)
[![MCU: EFR32FG22](https://img.shields.io/badge/EFR32FG22-Ready-brightgreen.svg)](#硬件支持)
[![Panels](https://img.shields.io/badge/Panels-FS091%2F093%20%7C%20JS0E1%2F0C2%2F072-red.svg)](#按主控和屏幕选固件)
[![Display](https://img.shields.io/badge/Display-2.2%22%20212%C3%97104%20BWR-red.svg)](#硬件支持)
[![Web NFC](https://img.shields.io/badge/Config-Web%20NFC-orange.svg)](web/GU440.html)

面向 **SES-imagotag Vusion 2.2（`GU440`）** 系列 212×104 黑白红三色墨水屏的开源 **NFC 时钟固件**（附带配套网页校时与表盘编辑工具），两款硬件型号均为 **`GU440`**，同时支持 **`CC2510F32`（板号 `RFRTx023B` / `EDG3-0220-A`）** 与 **`EFR32FG22`（板号 `RFRTx023L` / `EDG3-0220-B`）** 两套主控方案以及 **`FS` / `JS`** 两个屏幕家族。因为这两款价签本身没有蓝牙，所以通过板载 NFC 碰一碰完成校时、切换表盘与修改底图。

> **项目简介（English）**：Open-source NFC clock firmware for SES-imagotag Vusion 2.2 GU440 (`CC2510F32` board `RFRTx023B` / EDG3-0220-A and `EFR32FG22` board `RFRTx023L` / EDG3-0220-B) supporting both `FS` and `JS` 212×104 BWR panels. Licensed under GPL-3.0.

> **快速入口**
> - **在线网页入口（GitHub Pages，Android Chrome）**：[导航页](https://chx818.github.io/ses-gu440-clock/web/) · [GU440 画布版](https://chx818.github.io/ses-gu440-clock/web/GU440.html) · [旧版便签入口](https://chx818.github.io/ses-gu440-clock/web/legacy/)
> - **接线、解锁与刷入教程（双平台完整版）**：[docs/FLASHING.zh-CN.md](docs/FLASHING.zh-CN.md)（含 CC2510 `ESP32-S3 CherryDAP` CC-Debug 接线图，以及 EFR32FG22 免 `nRST` DCI 解锁与 SWD 防偷电指南）
> - **ESP32-S3 CC-Debug 探针**：[ESP32-S3-CherryDAP-cJTAG-SWire](https://github.com/chx818/ESP32-S3-CherryDAP-cJTAG-SWire)（已同步更新 CC-Debug 支持；新固件诊断日志 `logbuf` 迁至 `0xF2E0`，`report` / `refurbish` 回执校验需使用已更新 `REPORT` 指针的探针）
> - **低功耗与 NFC 门控说明**：[docs/power-and-nfc.zh-CN.md](docs/power-and-nfc.zh-CN.md)（CC2510 PM2 深睡勘误 workaround、安全 XDATA 布局、`FD` 门控与 `rf_guard` 让总线保护）
> - **EFR32FG22 预编译固件与源码说明**：[releases/efr32fg22/](releases/efr32fg22/README.md) · [firmware/efr32fg22/README.md](firmware/efr32fg22/README.md)

---

## 效果预览

### 16 种表盘布局与纯图片模式

自由画布支持横竖屏，时间与日期可独立缩放、拖动、旋转。请配合新版画布固件使用，详见 [使用说明](USAGE.zh-CN.md)。

通过单文件网页编辑器 [web/GU440.html](web/GU440.html) 一键切换布局、编辑文字或自由绘制底图，无需重刷固件：

![ses-gu440-clock 16 种布局预览](docs/images/templates.png)

原有布局包括**经典 · 时间居左**、**留白 · 时间居右**、**自由画布 · 底图**、**细线 · 轻笔画**、**原版 · 无温度**、**右侧细体 · 全黑 12 小时**、**整月日历** 与 **日历 + 时间**。

新增星历、岁时、月历配月相、月历配节气，以及日程、专注、旅行票根和一句话海报。四款离线历法需要先升级对应的画布固件。请按主控和屏幕系列分别选型。本次更新通过主机端测试，表中的实测记录来自此前屏幕驱动测试。

[查看历法计算口径和自定义选项](USAGE.zh-CN.md#almanac)

### 整月农历日历与经典样式

| 整月农历日历（含干支生肖、ISO 周次与芯片温度） | 经典 M3 风格默认样式 |
| :---: | :---: |
| ![整月日历预览](docs/images/calendar-preview.png) | ![经典样式预览](docs/images/preview.png) |

---

## 核心特性

- **NFC 校时、FD 门控与让总线保护**：硬件本身没有蓝牙，因此直接利用板载 NFC（1K NTAG）配合本机 Sleep Timer 实现校时、表盘切换与底图更新。CC2510 默认发布构建启用 **`NT3H2111` `FD`（`P1_1`）严格门控**：有场时零 I²C，离场上升沿中断立即唤醒处理（ACK 提示由 4 秒缩短至 1 秒）；同时内置 `rf_guard`，若手机快速重连使场重新拉低则立即放弃本轮 I²C。德卡 T10 持续载波实测：保持有场 `0/20` ACK，每次掉场 1.5 秒 `20/20` ACK；`FIELD_KEEP_POLL` 仅保留在 `auto-keep.bin` / `canvas-keep.bin` 实验构建中。
- **CC2510 PM2 深睡与安全内存布局**：默认构建空闲进入 **PM2**（数据手册典型 0.5 µA / 最大 1 µA，相比旧版 PM1 典型 220 µA），集成 TI 勘误 SWRZ014D Issue 1 DMA ch0 workaround 与 `tSLEEPmin` 保护。保持区变量位于 `0xF000–0xFDA1`（`logbuf` 在 `0xF2E0`），XSEG 链接至 `0xF310–0xFDF3`，不再占用 8051 DATA 镜像 `0xFF00–0xFFFF`；实板 µA 电流待万用表实测。
- **配套单文件 Web NFC 校时与表盘页**：托管 [web/GU440.html](web/GU440.html) 到 HTTPS 后即可用安卓 Chrome 直接校时、选表盘、改文字或绘制底图（支持缝合像素 12 / 正格点黑 16 点阵与本机草稿）。
- **混合刷新策略（按屏幕家族独立适配）**：
  - 上电、整点、每天本地 `00:00` 跨日以及 NFC 提交画面时执行三色全刷（FS 约 38～39 s，JS0E1 约 25 s，JS0C1 约 39 s）；
  - 同小时换分采用黑白差分局刷：**FS 家族**（6 字节波形）实测 **`1.529 s`**，**JS 家族**（`clean.bin` 7 字节波形）实测 **`1.546 s`**（`JS0C1` 80 字节波形实测 **`2.040 s`**，`quick.bin` 极速版 `784 ms`）；
  - **纯月历模式**无时分显示，已修正为不执行分钟或整点定时刷新，仅在首次显示、NFC 写入/校时与午夜跨日时全刷。
- **2000～2099 离线农历日历与多国节日注入**：固件与网页共用同一份压缩月首表，支持周末红字、当日红底白字、干支生肖年（按正月初一切换）与 ISO 周次。四款历法模板支持从网页经 NFC 注入节日规则与 24×12 点阵（存储于 W25X10 `slot+0x1700`）：预设中国综合 **27 条**、中国全量 **40 条**、美国 **16 条**、日本 **15 条**、仅公历、仅农历（8 个内置传统节日）或关闭。CC2510 严格构建支持 ≤9 条内嵌及 10～40 条 `47 03` 资源分包（第 0 包自动擦除 `+0x1000` 配置扇区）；`EFR32FG22` 与 `auto-keep` / `canvas-keep` 暂只支持 ≤9 条内嵌包。
- **片内温度显示**：CC2510 读取 12 位 ADC 通道 14、EFR32FG22 读取片内 EMU 温度（均未做单点校准，可能高于室温，仅供参考），随全刷更新；可选「原版 · 无温度」布局隐藏，自由画布时钟置于右上角时优先显示时钟。
- **自动走时与漂移补偿**：CC2510 使用 26 MHz 晶振校准低频 RC + Sleep Timer，EFR32FG22 使用 LFRCO + RTCC；首次 NFC 校时建立基准，6 小时～90 天内再次校时自动估算频偏并以 `1/16` 低频周期为单位做分数累积补偿，结果连同 CRC 持久化于 NTAG 用户块 `0x36`。
- **双槽安全画布存储（掉电保留）**：CC2510 使用外置 W25X10 的 `0x4000～0x7FFF`（双 8 KiB 槽）；EFR32FG22 无须外挂 Flash，直接使用片内 Flash 最后两页（`0x3C000 / 0x3E000`，各 8 KiB）。两平台均为整包校验 CRC 与长度通过后才提交新槽，重启自动选择较新有效槽，全空时载入出厂默认五行模板。

---

## 硬件支持

| 型号 | 主控 | 屏幕 | 存储 / NFC | 调试接口 | 当前状态 |
| :--- | :--- | :--- | :--- | :--- | :--- |
| SES-imagotag Vusion 2.2（`GU440`，板号 `RFRTx023B` / `EDG3-0220-A`） | TI **CC2510F32**（8104） | 212×104 黑白红（`SE2213FS` / `SE2213JS`） | W25X10 双槽 / 1K NTAG（`0x55`） | 正面 CC-Debug（ESP32-S3 CherryDAP） | **已支持**（画布版 + 经典版） |
| SES-imagotag Vusion 2.2（`GU440`，板号 `RFRTx023L` / `EDG3-0220-B`） | Silicon Labs **EFR32FG22**（C121GG QFN40，256 KiB Flash / 32 KiB RAM） | 212×104 黑白红（`SE2213JS0E1` / `JS0C2` / `JS072` / `FS`） | 片内双槽（`0x3C000/0x3E000`）/ `NT3H2111`（`0x55`） | 背面 SWD（DAPLink，免 `nRST` 解锁） | **已支持**（画布版 + JS 局刷 `1.546 s`） |

> 屏幕料号说明：`SE2213JS0E1` 为 OEM 定制料号，对应公开标准型号 **Pervasive Displays `E2213JS0C1 / 0C2`**（规格书 `1P227-00`，24-pin FPC、w.iTC、每帧 2,756 字节）；详细参数与 OTP 实测见 [docs/refresh-notes.zh-CN.md](docs/refresh-notes.zh-CN.md)。

### 硬件接线速查

> **注意**：全部信号为 **3.3 V 电平**，禁止接 5 V；严禁同时装电池和接外部 `3.3 V`；不要同时连接两个目标板。完整解锁、防偷电与刷写步骤见 [docs/FLASHING.zh-CN.md](docs/FLASHING.zh-CN.md)。

#### CC2510F32（`GU440`，板号 `RFRTx023B` / `EDG3-0220-A`，正面 CC-Debug）

![CC2510 / ESP32-S3 CherryDAP CC-Debug 接线图](docs/images/cc2510-wiring.jpg)

> **原图说明**：底图来自开源仓库 [andrei-tatar/imagotag-hack](https://github.com/andrei-tatar/imagotag-hack) 的 [`pictures/debug_port.png`](https://github.com/andrei-tatar/imagotag-hack/blob/master/pictures/debug_port.png)；本图在原图基础上补充了 ESP32-S3 CherryDAP 的 GPIO 标注、可选供电与安全提示。

| ESP32-S3（CherryDAP） | CC2510 焊盘 | 功能 | 说明 |
| :--- | :--- | :--- | :--- |
| `GPIO16` | `P2_1` | `DD` 调试数据 | TI 官方 CC-Debug Data |
| `GPIO17` | `P2_2` | `DC` 调试时钟 | TI 官方 CC-Debug Clock |
| `GPIO6` | `RST` | 芯片复位 | 独立 3.3 V `RESET_N` |
| `GND` | `GND` | 共地 | 必接 |
| `3V3` | `VCC` | 供电（可选） | 无电池时接；独立供电时不接（`P0_2` 不接） |

#### EFR32FG22（`GU440`，板号 `RFRTx023L` / `EDG3-0220-B`，背面 SWD）

![EFR32FG22（GU440 / RFRTx023L / EDG3-0220-B）背面 SWD 测试点与飞线实拍](docs/images/efr32fg22-wiring.jpg)

| DAPLink（CMSIS-DAP / SWD） | EFR32FG22 脚位（QFN40） | 功能 | 说明 |
| :--- | :--- | :--- | :--- |
| `SWCLK` | `PA01`（第 22 脚） | SWD 时钟 | 默认弱下拉，勿误接第 24 脚 `PA03` |
| `SWDIO` | `PA02`（第 23 脚） | SWD 数据 | 默认弱上拉，无需接 `nRST` |
| `GND` | `GND` | 共地 | 必接 |
| `3V3` | `VDD` | 供电 | 3.3 V；冷启动需注意 SWD 寄生偷电，建议直接拔插探针 USB |

### 按主控和屏幕选固件

**JS 屏可试用开机自动识别版** [CC2510](releases/cc2510/auto.bin) · [EFR32FG22](releases/efr32fg22/auto.bin)。同为 JS 的屏也可能使用不同波形格式。CC2510 已在 JS0C1 和 JS0E1 上验证自动选择，EFR32FG22 自动版待上板，FS 请继续选专版。见[升级与擦写说明](docs/FLASHING.zh-CN.md)。

主控和屏幕独立选型。先看主控，再看屏幕背面 SE2213 后面的字母。不能从主控推断屏幕型号。

| 主控 | FS091 / FS093 | JS0E1 / JS0C2 / JS072 |
| --- | --- | --- |
| CC2510 | [canvas.bin](releases/cc2510/canvas.bin) · 已实测 | [一键擦写 JS](ERASE-CC2510-JS.cmd) · [auto.bin](releases/cc2510/auto.bin) · JS0C1、JS0E1 已实测 |
| EFR32FG22 | [fs.bin](releases/efr32fg22/fs.bin) · 已编译，待上板 | [clean.bin](releases/efr32fg22/clean.bin) · 已实测 |

在项目根目录选择一条命令。屏幕参数支持完整料号、后缀或 FS / JS 简写。

```sh
sh firmware/build.sh cc2510 FS093
sh firmware/build.sh cc2510 JS0C2
sh firmware/build.sh efr32fg22 FS091
sh firmware/build.sh efr32fg22 SE2213JS0E1
```

脚本只编译，CC2510 输出到 `build/`，EFR32FG22 输出到 `firmware/efr32fg22/build/`，文件名同上表。未知完整料号会报错。固件不自动识别屏幕，不同主控的镜像不可互刷。

---

## 快速导航

- **使用教程（推荐先看）**：[USAGE.zh-CN.md](USAGE.zh-CN.md)
- **接线、解锁与刷入指南（CC2510 & EFR32FG22）**：[docs/FLASHING.zh-CN.md](docs/FLASHING.zh-CN.md)
- **预编译固件**：[releases/cc2510/](releases/cc2510/README.md) · [releases/efr32fg22/](releases/efr32fg22/README.md)（均含 SHA-256 校验）
- **网页画布编辑器（两主控通用）**：[web/GU440.html](web/GU440.html)
- **技术文档**：
  - [EFR32FG22（RFRTx023L）源码与工具说明](firmware/efr32fg22/README.md)
  - [低功耗（PM2 深睡）与 NFC 场检测（FD）门控说明](docs/power-and-nfc.zh-CN.md)
  - [协议、Flash 布局与架构说明](docs/protocol-and-architecture.zh-CN.md)
  - [刷新实验记录、FS/JS 对比与 OTP 实测](docs/refresh-notes.zh-CN.md)
  - [面板极性与红色平面分析](docs/display-polarity-analysis.zh-CN.md)

---

## 仓库结构

```text
.
├── firmware/
│   ├── build.sh         # 按 <主控> <屏幕家族> 统一构建入口
│   ├── cc2510/          # CC2510F32 固件源码与 build.sh
│   └── efr32fg22/       # RFRTx023L EFR32FG22 固件源码与 DAPLink SWD 工具
├── releases/
│   ├── cc2510/          # 预编译固件（auto/canvas/canvas-js/canvas-js0c1*/clock/prepare/calibration/refurbish 及 keep/nofd/pm1 对照版）
│   └── efr32fg22/       # 预编译固件（auto.bin / clean.bin / quick.bin / clock.bin / fs.bin）
├── web/                 # 通用 Web NFC 画布编辑器与单文件打包脚本（含 legacy/ 旧版入口）
├── android/             # Android 配套应用源码（调试签名 APK 不入库）
├── tools/               # 资源生成与辅助脚本（字库/农历表/刷写封装）
├── tests/               # 主机端协议、渲染、画布、节日注入与浏览器自动化测试
├── docs/                # 接线刷入教程、PM2/FD 说明、技术文档、接线图与预览图片
├── LICENSES/            # 第三方许可证（SIL OFL 1.1）
├── USAGE.zh-CN.md       # 完整使用教程
├── NOTICE               # 第三方致谢与字库声明
└── LICENSE              # GNU GPL v3.0
```

---

## 从源码构建与测试

依赖：`sdcc`（实测 4.5.0）、`makebin`、`gcc`、`node`、`python3`（可选 `Pillow` 与 Chrome 用于浏览器/预览校验）。

```sh
# 1. 构建 CC2510 固件（产物输出至 build/，已被 .gitignore 忽略）
sh firmware/cc2510/build.sh canvas       # 画布版（推荐）：C2 快刷 + 农历 + 温度 + 午夜全刷
sh firmware/cc2510/build.sh              # 经典版：每分钟全刷基线
sh firmware/cc2510/build.sh prepare      # 一次性 NTAG1K 出厂配置初始化程序
sh firmware/cc2510/build.sh calibration  # 三色极性校准图

# 2. 重新打包单文件网页编辑器 web/GU440.html
node web/bundle.js

# 3. 运行主机端单元测试与渲染测试
node tests/test.js
gcc -Wall -Wextra -Werror -iquote firmware/cc2510 tests/test.c -o build/test && ./build/test < build/test.ndef
gcc -O2 -Wall -Wextra -Werror -iquote firmware/cc2510 tests/test_render.c -o build/test_render && ./build/test_render
node tests/test_canvas.js
gcc -O2 -Wall -Wextra -Werror -iquote firmware/cc2510 tests/test_canvas.c -o build/test_canvas && ./build/test_canvas
gcc -O2 -Wall -Wextra -Werror -iquote firmware/cc2510 -DFAST_C2 tests/test_fast.c -o build/test_fast && ./build/test_fast
python3 tests/test_schedule.py
```

可选的浏览器端 16 模板一致性校验（默认使用 Windows Chrome 与微软雅黑标签字体，可通过环境变量 `CHROME_BIN` / `LABEL_FONT` 覆盖）：

```sh
python tests/test_browser.py
```

Android 配套应用构建需要 JDK 11、Android SDK Platform 32 与 Build Tools 33.0.2（设置 `ANDROID_HOME` 后运行 `android/build.ps1`，产物与签名密钥均不会提交至 git）。

---

## 路线图

- [x] CC2510F32 离线时钟固件（经典版 / 画布版 / JS 自动识别 `auto.bin`）
- [x] CC2510 PM2 深睡（含 SWRZ014D Issue 1 DMA workaround 与安全 XDATA 布局）、NFC `FD` 严格门控 + `rf_guard` 让总线保护（T10 实测通过）
- [x] 纯月历省电修正（取消整点全刷，实板跨 16:00 验证通过）与多国节日 NFC 注入（T10 实测 27/40 条分包重写通过）
- [x] EFR32FG22（`RFRTx023L`）完整画布版、片内双槽存储、`NT3H2111` 初始化与免 `nRST` DCI 解锁
- [x] FS / JS 两个屏幕家族差分局刷（`FS091/093` `1.529 s`、`JS0E1` `1.546 s`、`JS0C1` `2.040 s`，已实测 `JS0E1` / `JS072` / `JS0C1`；`JS0C2` 未实测）与午夜强制全刷
- [x] 16 种预设表盘、自由画布、2000～2099 离线农历日历与片内温度
- [x] 单文件 Web NFC 画布编辑器（两主控通用）与漂移补偿持久化
- [x] 双平台硬件接线、DCI 解锁与刷入指南（[docs/FLASHING.zh-CN.md](docs/FLASHING.zh-CN.md)）
- [x] EFR32FG22 手机端 NFC 实传验证通过
- [ ] 安卓 Chrome Web NFC 多包写入与“不拿开自动重连”真机确认
- [ ] 万用表 µA 级待机电流实测
- [ ] 实板验证 `efr32fg22/auto.bin`、`efr32fg22/fs.bin` 及 `cc2510/canvas-js.bin` 交叉组合，以及 EFR32FG22 `kind=3` 节日资源分包适配
- [ ] 探索 FS 系列 OTP 自动识别特征，进一步合并为单主控单固件
- [ ] 同步更新 Android 配套应用并补齐长期功耗与走时实测

---

## 许可证与致谢

- 本项目源代码与文档采用 **[GNU General Public License v3.0 (GPL-3.0)](LICENSE)** 开源。
- 内置点阵字模衍生自 **正格点黑 16**、**DotGothic16** 与 **缝合像素字体 12 简体等宽版**，遵循 **[SIL OFL 1.1](LICENSES/SIL-OFL-1.1.txt)**。详见 [NOTICE](NOTICE)。
- 参考与鸣谢：[andrei-tatar/imagotag-hack](https://github.com/andrei-tatar/imagotag-hack)、[georgestephanis/hacking-imagotags](https://github.com/georgestephanis/hacking-imagotags)、[TenOfNine/imagotag-vusion-esl-reverse-engineering](https://github.com/TenOfNine/imagotag-vusion-esl-reverse-engineering)、[PervasiveDisplays/EPD_Driver_GU_small](https://github.com/PervasiveDisplays/EPD_Driver_GU_small)、[ZinggJM/GxEPD2](https://github.com/ZinggJM/GxEPD2)、[SiliconLabs/gecko_sdk](https://github.com/SiliconLabs/gecko_sdk) 与 [ESP32-S3-CherryDAP-cJTAG-SWire](https://github.com/chx818/ESP32-S3-CherryDAP-cJTAG-SWire)；并查阅 TI SWRS055G / SWRA124、NXP NT3H2111/2211、Good Display GDEW0213Z16 及 Pervasive Displays `1P227-00` 公开资料。
