# 接线、解锁与固件刷入指南

## JS 屏开机识别（实验版）

每种主控各有一份 `auto.bin`。启动时用 0xA2 读两次面板前 160 字节，检查分辨率、表头及重复间距。只在两次完全一致并匹配已知布局时启用 56 或 80 字节差分波形。未知布局只走 JS 三色全刷。日志第 24、25 字节（从 0 开始）分别是两次读取的差异掩码、布局长度（0、56 或 80）。读取不改写 OTP。CC2510 同一镜像已在 JS0E1（56）和 JS0C1（80）实测自动选表与换分。EFR32FG22 自动版待上板。

- **仅适用于 JS 屏。** 已采集一片 FS093 样本，当前自动版不会识别为 JS。FS091、FS093 请继续用 FS 固件。没有把读取失败或全 FF 当作 FS 的依据。
- 保留画布升级用 `tools/install.ps1 -AutoPanel -Replace`（CC2510）或 `python firmware/efr32fg22/device.py flash --file releases/efr32fg22/auto.bin`。CC2510 空槽直接使用内置五行画面，保留自定义画布双槽；自动版空闲进入 PM2 深睡并由 FD 门控 NFC 轮询（见 [power-and-nfc.zh-CN.md](power-and-nfc.zh-CN.md)），电池续航待测。
- 翻新擦写用 `ERASE-CC2510-AUTO.cmd` 或 `ERASE-EFR32FG22-AUTO.cmd`，同样会清空画布。构建命令为 `sh firmware/build.sh cc2510 AUTO` 或 `sh firmware/build.sh efr32fg22 AUTO`。

## 单独修复 CC2510 NFC

已刷本项目发布版且有原厂旧记录或只读问题，可接 CherryDAP 后运行 `REPAIR-CC2510-NFC.cmd`。清空 NFC 用户区（含旧校时记录），写入空 NDEF 并校验，保留 UID、I²C 地址和外置画布。临时替换主控前几页再恢复原页，期间不要断电。运行前等刷新完成并移开手机。使用 `--dry-run` 可以离线检查文件。

## Windows 一键擦写

**双击立即擦写，无二次确认。只连接目标板，先核对主控与屏幕排线。** 等屏幕停止刷新再操作。脚本放在仓库根目录，依赖同一仓库的工具和发布镜像，不能单独复制。

| 主控 | FS091 / FS093 | JS0E1 / JS0C2 / JS072 |
| --- | --- | --- |
| CC2510F32 + CherryDAP | ERASE-CC2510-FS.cmd | ERASE-CC2510-JS.cmd |
| EFR32FG22 + DAPLink | ERASE-EFR32FG22-FS.cmd | ERASE-EFR32FG22-JS.cmd |

**CC2510 的 JS 屏统一双击 [ERASE-CC2510-JS.cmd](../ERASE-CC2510-JS.cmd)**，与 `ERASE-CC2510-AUTO.cmd` 使用同一个自动版，包含 JS0C1 和 JS0E1。仅在需要固定 80 字节波形时使用 `ERASE-CC2510-JS0C1.cmd`。EFR32FG22 的 JS 入口仍使用 clean.bin。

- 先检查 SHA256，随后擦写、回读校验、发送电脑本地时间。命令行追加 `--dry-run` 只检查镜像、路径和依赖，不打开 USB。
- CC2510 要有 Python、pyusb、libusb-package 和相邻的 CherryDAP 工程。可用环境变量 `CC2510_TOOL` 指向 `cc2510.py`。识别使用 `--drive-reset`，写入调用同一驱动的 `enter(True)`。B6 先整片擦除解锁，B2 直接进入分页擦写。末页必须为空。脚本逐页写入并回读，覆盖 31 页应用区并核对保留页。请等终端显示完成再断电。
- **CC2510 所有 ERASE 入口会清空 W25X10 的整个 128 KiB 主存储区。** 临时程序只接受 EF 30 11，整片读回验空后将 2260 字节历法字库写入 0x8000 并逐字节校验。失败时停在临时程序，排查后重新执行脚本。自动版空槽使用内置五行画面。普通保留画布升级仍使用 tools/install.ps1。
- CC2510 的 ERASE 脚本会初始化匹配的 NTAG 写权限，清除旧 NDEF 和校时数据，回读核对空记录与配置。未知配置或校验失败会停在临时程序。请移开手机。新版 NT3H2111 可能出厂为 CC `E1 11 6D 00`、AUTH0 `0xEE`（映射版本 1.1、等效关闭密码保护）；当前 `refurbish.bin` / `prepare.bin` 同时接受 `0x10/0x11` 映射与 `AUTH0 > 0xEB`，旧板和这类新 FS091 板都能直接使用一键脚本。已刷好的 JS 自动版如只需初始化权限，请使用 `tools/install.ps1 -AutoPanel -PrepareNfc -Replace`，保留画布和原 NDEF。
- EFR32 需要 Python 和 pyOCD。原厂锁定时通过 DCI 执行设备擦除，锁定时无法先读取具体型号，请确认接的是 RFRTx023L。需要冷启动时按提示拔插同一探针 USB，不换板。已解锁时校验 DEVINFO 后清空 256 KiB 主 Flash。两种情况都会清除片内画布。需要保留画布的升级请走下文普通烧录流程。
- EFR32FG22 的 ERASE 脚本不单独写入 NTAG 配置。


本文档覆盖 **SES-imagotag Vusion 2.2（`GU440`）** 两套已实测硬件方案的接线、解锁、初始化与烧录步骤：

- **`CC2510F32`（板号 `RFRTx023B` / `EDG3-0220-A`）**：通过 **ESP32-S3 CherryDAP（CC-Debug）** 烧录，正面焊盘。
- **`EFR32FG22`（板号 `RFRTx023L` / `EDG3-0220-B`）**：通过 **DAPLink（CMSIS-DAP / SWD）** 免 `nRST` 解锁与烧录，背面焊盘。

> **通用安全铁律**
> - **全部信号为 3.3 V 电平**，**禁止接 5 V**；先共地（`GND`）。
> - **严禁同时装电池和接外部 3.3 V**：目标板独立供电时不接探针 `VCC / 3V3`。
> - **不要同时连接两个目标板**（尤其是多协议探针共用复位线时）。
> - **先看主控，再看屏幕背面 `SE2213` 后的字母**：主控和屏幕是自由组合的，不能从主控推断屏幕型号，不同主控的固件**不可互刷**。

---

## 0. 选固件对照表（主控 × 屏幕）

| 主控 | 屏幕 `FS091 / FS093` | 屏幕 `JS0E1 / JS0C2 / JS072` |
| :--- | :--- | :--- |
| **CC2510F32** | [`../releases/cc2510/canvas.bin`](../releases/cc2510/canvas.bin)（✅ 已实测） | [auto.bin](../releases/cc2510/auto.bin)（JS0C1、JS0E1 已实测） |
| **EFR32FG22** | [`../releases/efr32fg22/fs.bin`](../releases/efr32fg22/fs.bin)（🧪 已编译，待上板） | [`../releases/efr32fg22/clean.bin`](../releases/efr32fg22/clean.bin)（✅ 已实测 `JS0E1` / `JS072`；`JS0C2` 未实测） |

两套主控均为完整画布版，共用同一个网页编辑器 [`../web/GU440.html`](../web/GU440.html)。校验和分别见 [`../releases/cc2510/SHA256SUMS.txt`](../releases/cc2510/SHA256SUMS.txt) 与 [`../releases/efr32fg22/SHA256SUMS.txt`](../releases/efr32fg22/SHA256SUMS.txt)。

---

## 1. CC2510F32（`GU440`，板号 `RFRTx023B` / `EDG3-0220-A`）

### 1.1 CC-Debug 接线（ESP32-S3 CherryDAP）

CC2510F32 **只能通过 TI CC-Debug 接口**进行调试与烧录（不是标准 CMSIS-DAP / SWD / cJTAG）。焊盘位于主板正面：

![CC2510 / ESP32-S3 CherryDAP CC-Debug 接线图](images/cc2510-wiring.jpg)

> **原图说明**：底图来自开源仓库 [andrei-tatar/imagotag-hack](https://github.com/andrei-tatar/imagotag-hack) 的 [`pictures/debug_port.png`](https://github.com/andrei-tatar/imagotag-hack/blob/master/pictures/debug_port.png)，本图在原图基础上补充了 ESP32-S3 CherryDAP 的 GPIO 对应标注、供电说明与安全提示。

| ESP32-S3 | CC2510 焊盘 | 功能 | 说明 |
| :--- | :--- | :--- | :--- |
| `GPIO16` | `P2_1` | `DD` 调试数据 | TI 官方协议确认 `P2_1` 为 Debug Data |
| `GPIO17` | `P2_2` | `DC` 调试时钟 | TI 官方协议确认 `P2_2` 为 Debug Clock |
| `GPIO6` | `RST` | 芯片复位 | 独立 3.3 V `RESET_N` |
| `GND` | `GND` | 共地 | 必接 |
| `3V3` | `VCC` | 供电（可选） | **无电池且确认支持 3.3 V 时接**；独立供电时不接 |

- **`P0_2` 不接**；禁止接 5 V。
- 焊盘位置参考 TI 官方手册 [CC2510 Datasheet](https://www.ti.com/lit/ds/symlink/cc2510.pdf)。

### 1.2 一次跑通刷入步骤（CC2510）

> 下面以配套探针 **[ESP32-S3-CherryDAP-cJTAG-SWire](https://github.com/chx818/ESP32-S3-CherryDAP-cJTAG-SWire)**（使用其 `tools/cc2510.py`）为例；也可用 CC Debugger 等标准 CC-Debug 烧录器直接写入 [`../releases/cc2510/`](../releases/cc2510/README.md) 中的 `.bin`。

1. **准备环境**：安装 Python 3，按 [ESP32-S3-CherryDAP-cJTAG-SWire](https://github.com/chx818/ESP32-S3-CherryDAP-cJTAG-SWire) 文档给 ESP32-S3 刷好固件，确认能识别到探针。
2. **接线并上电**：按上方接线图连接 `GPIO16→P2_1 (DD)`、`GPIO17→P2_2 (DC)`、`GPIO6→RST`、`GND→GND`（无电池时可接 `3V3→VCC`，严禁和电池同时接）。
3. **刷入固件**（在本仓库根目录 PowerShell 执行；仅适用于**已解锁**的 CC2510F32，不会自动擦除锁定原厂片）：

```powershell
# 若 cc2510.py 不在 ..\..\CherryDAP\tools\cc2510.py，请改成你的实际路径
$cc = "..\..\CherryDAP\tools\cc2510.py"

# 1) 首次新板（NFC 还是只读出厂状态）+ FS091/FS093 屏幕（已实测）
.\tools\install.ps1 -PrepareNfc -ToolPath $cc

# 2) 已初始化过 NFC 的板子直接刷/升级画布版
.\tools\install.ps1 -Replace -ToolPath $cc

# 3) 如果是 JS0E1/JS0C2/JS072 屏幕（已编译，待上板）
.\tools\install.ps1 -Js -Replace -ToolPath $cc

# 4) 如需回退到每分钟全刷的经典版
.\tools\install.ps1 -Classic -Replace -ToolPath $cc
```

> - `-PrepareNfc` 会先刷 `prepare.bin`（仅对匹配的 1K NTAG 配置写块 `0` 和 `0x38`，更新锁位及 CC 为可写，保留 I²C 地址与原 NDEF），校验回读包含 `e1 10 6d 00` 后再自动刷入主固件。
> - 恢复默认五行布局可使用 [`../tools/restore_face.py`](../tools/restore_face.py)。
> - 看到终端校验通过并复位后，用安卓 Chrome（HTTPS）打开 [`../web/GU440.html`](../web/GU440.html) 碰一次「仅校时」，屏幕开始刷新即表示成功。

如从源码自行编译（WSL 需安装 `sdcc`、`makebin`）：

```sh
sh firmware/build.sh cc2510 FS093       # 输出 build/canvas.bin
sh firmware/build.sh cc2510 JS0C2       # 输出 build/canvas-js.bin
sh firmware/cc2510/build.sh             # 经典全刷基线 build/clock.bin
sh firmware/cc2510/build.sh prepare     # NTAG1K 初始化 build/prepare.bin
sh firmware/cc2510/build.sh calibration # 三色极性校准图
```

### 1.3 CC2510 存储分区与外设要点

- 外置 **W25X10** Flash：画布版使用 `0x4000～0x7FFF`（双 8 KiB 槽，回读 CRC 与长度校验通过后提交）。
- 板载 **1K NTAG**（I²C 地址 `0x55`）：漂移补偿带 CRC 保存于用户块 `0x36`。

---

## 2. EFR32FG22（`GU440`，板号 `RFRTx023L` / `EDG3-0220-B`）

### 2.1 硬件差异与 SWD 接线

与 `RFRTx023B` / `EDG3-0220-A`（CC2510）不同，`RFRTx023L` / `EDG3-0220-B` 主控为 **Silicon Labs EFR32FG22（C121GG，QFN40）**，**正面没有调试焊盘**，SWD 焊盘位于**背面**。实测芯片 `DEVINFO` 为 **256 KiB Flash、32 KiB SRAM**（无须外挂 Flash，画布保存在片内最后两页）。

#### 芯片关键脚位（QFN40，每边 10 脚，从 1 脚圆点逆时针数）

| 芯片脚号 | 端口 / 功能 | 说明 |
| :---: | :--- | :--- |
| 第 11 脚 | `RESETn` | 低有效，内部弱上拉到 `DVDD`（典型 44 kΩ，35～55 kΩ）。板面紧贴 0201 电容，**解锁与烧录实测无需焊出 `RESETn`** |
| 第 22 脚 | `PA01`（`SWCLK`） | SWD 时钟，默认弱下拉（上电空闲约 `0.07 V`） |
| 第 23 脚 | `PA02`（`SWDIO`） | SWD 数据，默认弱上拉（上电空闲约 `3.28 V`） |

> ⚠️ **防踩坑**：不要按 `QFN32` 脚表误看成第 18/19 脚；`QFN40` 一定是 **第 22 脚 `PA01` / 第 23 脚 `PA02`**（也别顺着过孔错接到相邻的 **第 24 脚 `PA03`**）。

#### 板内连接表（实测核对）

![EFR32FG22（GU440 / RFRTx023L / EDG3-0220-B）背面 SWD 测试点与飞线实拍](images/efr32fg22-wiring.jpg)

> 注：左板（`0124`）为测试点手绘标注，右板（`0177`）为实际飞线实拍；焊线前建议断电用万用表通断档核对 `PA01 / PA02 / 3.3 V / GND`。

| 模块 | 引脚分配 |
| :--- | :--- |
| **DAPLink（SWD）** | `PA01` = `SWCLK`、`PA02` = `SWDIO`、`GND` 共地，目标板需 3.3 V 供电（**无需接 `nRST`**） |
| **屏幕（SE2213，24-pin FPC）** | `PC00` = MOSI（OTP 双向读）、`PC01` = SCK、`PC02` = CS、`PC03` = DC、`PC04` = RST、`PC06` = 供电使能（低有效）、`PA07` = BUSY（低有效） |
| **NT3H2111（NFC，I²C `0x55`）** | `PC05` = 供电使能（高有效）、`PD02` = SDA、`PD03` = SCL |

> 同系列 EFR32FG22 价签参考：[georgestephanis/hacking-imagotags](https://github.com/georgestephanis/hacking-imagotags)、[TenOfNine/imagotag-vusion-esl-reverse-engineering](https://github.com/TenOfNine/imagotag-vusion-esl-reverse-engineering)。注意这两个仓库对应的板型不同，具体背面测试点位置不可直接照搬，须以蜂鸣档通断核对 `PA01 / PA02` 为准。

### 2.2 免 `nRST` 解锁出厂 Debug Lock（仅新板执行一次）

> ⚠️ **不可逆警告**：`DEVICE_ERASE` 会**永久清空原厂固件，无法备份**。若原厂芯片处于 `Debug lock: Enabled`，`AP #0` 所有读取均返回 `FAULT ACK`，无法 dump 或 halt 内核。

#### 实测踩坑：SWD 寄生偷电（实测 `3.13 V`）

EFR32FG22 待机功耗为微安级，探针 `SWDIO / SWCLK` 会经芯片内部 ESD 钳位二极管往电源轨倒灌。实测只拔掉 `3.3 V` 电源线时，板上 `VDD` 仍被反灌维持在 **`3.13 V`**，**单拔 `3.3 V` 无法完成冷启动**。

- 需要真冷启动时：要么**直接拔插 DAPLink USB**（等 2 秒再插回），要么同时断开 `3.3 V + SWCLK + SWDIO` 并对板子 `VDD-GND` 放电。

#### 实测 DCI 解锁流程（已验证免 `nRST` 一次通过）

通过 `pyOCD` 直接访问 **Series 2 DCI（`AP #1`）**（`DCIID` 寄存器 `0x10FC` 值为 `0x000dc11d`）：

| 寄存器 / 命令 | 偏移 / 值 | 说明 |
| :--- | :--- | :--- |
| `DCI_WDATA` | `0x1000` | 写命令字（写前必须确认 `WPENDING == 0` 且 `RDATAVALID == 0`） |
| `DCI_RDATA` | `0x1004` | 读应答字（高 16 位状态码，`0x0000` 成功，`0x0001` 非法命令） |
| `DCI_STATUS` | `0x1008` | bit 0 = `WPENDING`，bit 8 = `RDATAVALID` |
| `DCIID` | `0x10FC` | 正常应读出 `0x000dc11d` |
| `GET_STATUS` | `[0x00000008, 0xFE010000]` | 查锁状态（实测锁定时 `sestatus[3] = 0x27`） |
| `DEVICE_ERASE` | `[0x00000008, 0x430F0000]` | 整片擦除解锁（实测返回 `0x00000004` = `SE_RESPONSE_OK`） |

`DEVICE_ERASE` 返回 `0x00000004` 后，**断电冷启动一次**（拔插探针 USB）即可释放硬件锁：

- 解锁后实测：`sestatus[3] = 0x00000002`（`Debug lock: Disabled`、`Secure debug: Disabled`、`Device erase: Enabled`）；
- OpenOCD 直连识别 `SWD DPIDR = 0x6ba02477`、`Cortex-M33 r0p4`（`CPUID = 0x410fd214`），`FLASH[0x00] = 0xffffffff`。
- 解锁后日常调试与烧录**不再需要 `nRST` 或抢冷启动窗口**。

#### 解锁脚本 [`firmware/efr32fg22/unlock.py`](../firmware/efr32fg22/unlock.py)

本仓库已整理好免 `nRST` 的解锁/查锁脚本（支持 **USB 热插拔自动重连**，直接绕开 SWD 偷电问题；已严格按 `dci_drain` + `WPENDING == 0 && RDATAVALID == 0` 时序实现，实测一次返回 `0x00000004`）：

```powershell
Set-Location firmware\efr32fg22
python unlock.py             # 默认只读：拔插一次 DAPLink USB 抓窗口并查看锁状态
python unlock.py --erase     # 交互输入 ERASE 确认后执行 DEVICE_ERASE 解锁
```

> 擦除返回 `0x00000004` 后，按提示**拔插一次 DAPLink USB** 完成真冷启动，再运行 `python unlock.py` 确认解锁。**切勿用 `unlock.py --erase` 升级时钟固件**（会清空原厂内容及片内画布槽）。

### 2.3 一次跑通刷入步骤（EFR32FG22）

#### 前置依赖

```powershell
# 主机 Python 依赖
pip install pyocd
```

```sh
# 若需编译新板 RAM 探测/NFC 初始化程序，或从源码编译固件（在 WSL 执行）
sudo apt install -y gcc-arm-none-eabi binutils-arm-none-eabi
```

> 多只 CMSIS-DAP / DAPLink 同时插在电脑上时，先执行 `$env:PROBE_ID="<你的探针序列号>"`（脚本会自动提示可用序列号）。

#### 第 1 步：确认接线（免 `nRST`）
按 2.1 节接好 `PA01 (SWCLK)`、`PA02 (SWDIO)`、`GND`、`3V3`（拆电池，禁接 5 V）。

#### 第 2 步：解锁出厂 Debug Lock（仅新板一次；已解锁跳过）

```powershell
Set-Location firmware\efr32fg22
python unlock.py --erase
```

1. 终端提示警告后输入 `ERASE` 回车，脚本进入 `USB_WATCH_START` 热插拔监听；
2. **拔掉 DAPLink USB 等 2 秒再插回**（绕开 SWD 偷电完成真冷启动）；
3. 看到 `ERASE RESPONSE = 0x00000004`（`SE_RESPONSE_OK`）后，**再拔插一次 DAPLink USB**（释放硬件锁）；
4. 执行 `python unlock.py`（只读），看到 `Debug lock (hw status): Disabled` 即解锁完成。

#### 第 3 步：新板一次性探测并开放 NFC 写入（仅空片执行；已初始化跳过）

```powershell
wsl sh probe.sh
python probe.py probe      # 只读检查 NT3H2111（地址 0x55）、屏幕复位与外置 Flash
wsl sh probe.sh prepare
python probe.py prepare    # 将 CC 从 E1 10 6D 0F 改为 E1 10 6D 00，保留原用户区 CRC
```

> 预期结果：脚本不抛 `RAM operation failed` 异常，并打印 16 个十六进制状态字（`probe` 第 12 个字、`prepare` 第 1 个字为 `0xcafe`）。

#### 第 4 步：烧录固件并校时（日常升级只跑这一步）

直接刷预编译镜像（根据屏幕背面 `SE2213` 后的字母选 **`clean.bin`（JS）** 或 **`fs.bin`（FS）**；**切勿用全片擦除升级**，以免清空片内 `0x3C000 / 0x3E000` 画布双槽）：

```powershell
# JS0E1 / JS072 屏幕（已实测；JS0C2 未实测）
python device.py flash --file ..\..\releases\efr32fg22\clean.bin

# FS091 / FS093 屏幕（已编译，待上板）
# python device.py flash --file ..\..\releases\efr32fg22\fs.bin

# 只读检查运行状态（不复位）
python device.py status
```

> 预期结果：终端打印 `verified`、当前时间以及 `state=4 ... slot=40`（或 `60`）、`timeout=0`。如果从源码自行编译，先执行 `wsl sh build.sh clean`（或 `fs`），再运行 `python device.py flash --image clean` 即可。

#### 第 5 步：手机碰卡验收

用安卓 Chrome（HTTPS）打开 [`../web/GU440.html`](../web/GU440.html)，点「仅校时」碰一次即可同步时间；若要换表盘或底图，按 [`../USAGE.zh-CN.md`](../USAGE.zh-CN.md) 分包写入。

---

## 3. 常见报错与排查速查

| 现象 | 原因与处理 |
| :--- | :--- |
| EFR32 报 `cannot read IDR` / `SWD ack not OK @ 0 JUNK` | 核对是否接在 `QFN40` 第 22/23 脚（易错接 `PA03` 或反接 `CLK/DIO`）；未解锁时只有上电/唤醒窗口会回 ACK，先做冷启动再抓连接 |
| 拔掉 EFR32 的 `3.3 V` 线后芯片仍不重启 | **SWD 寄生偷电**（实测可达 `3.13 V`），请改拔探针 USB 或同时断开 `CLK/DIO` 并给 `VDD-GND` 放电 |
| `AP #0` 读 `CPUID / FLASH` 全报 `FAULT ACK` | 出厂 **Debug Lock** 已开启，无法 dump/halt；确认 `sestatus[3]` bit 1（`Device erase`）为 1 后再发 `0x430F0000` 解锁 |
| DCI 返回 `0x00010004` | `SE_RESPONSE_INVALID_COMMAND`；检查是否未先排空邮箱、或未同时等待 `WPENDING == 0 && RDATAVALID == 0` 就连续写入 |
| `DEVICE_ERASE` 返回 `0x00000004` 后仍读不到 `CPUID` | 需**彻底断电重上电一次**才会释放硬件调试锁 |
| 通电时蜂鸣档量 `DIO` 和 `3.3 V` 响 | 误报！同电位（3.28 V vs 3.28 V）带电测量会直接响，务必**彻底断电后再用电阻档**测 |
| 误把 `3.3 V` 短暂碰到 `SWDIO` | `SWDIO` 本身是 3.3 V 电平且默认上拉，短时间误碰通常不会烧芯片或探针；断电确认对 `GND/VDD` 非 `0 Ω` 短路后复测 `DPIDR` 即可 |
| JS 屏刷 CC2510 版 `C2` 后 BUSY 卡死 > 90 s | `FS` 与 `JS` 波形格式不同（6 B vs 7 B）；请按第 0 节对照表刷对应屏幕家族的固件 |
| 多只 CMSIS-DAP / DAPLink 探针同时插着 | 存在多只探针时，按 `probe.py` 中的环境变量指定目标 DAPLink 序列号，避免误连其他探针 |
