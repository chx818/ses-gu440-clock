# CC2510F32 预编译固件

本目录存放面向已解锁 **SES-imagotag Vusion 2.2（`GU440`，板号 `RFRTx023B` / `EDG3-0220-A`，CC2510F32 / 8104）** 的通用预编译时钟固件镜像，校验和见 [SHA256SUMS.txt](SHA256SUMS.txt)。

| 文件 | 说明 | 推荐用途 |
| :--- | :--- | :--- |
| `auto.bin` | JS 屏启动双读，按布局选 56 或 80 字节表，未知时仅全刷；**默认 PM2 深睡 + FD 严格门控 NFC（场中零 I²C，重连时立即让出总线）** | JS0C1 实测局刷约 2.04 秒，JS0E1 实测约 1.53 秒；FS 请用 `canvas.bin` |
| `canvas.bin` | FS091 / FS093 **画布版（推荐）**：Web NFC 自由画布、16 种预设表盘、2000–2099 离线农历、片内温度、C2 分钟快刷与本地午夜强制全刷；**默认 PM2 + FD 严格门控** | 日常 FS 面板 |
| `canvas-js.bin` | JS0E1 / JS0C2 / JS072 画布版，采用 JS 差分波形；默认 PM2 + FD 严格门控 | JS 面板通用画布 |
| `canvas-js0c1.bin` | JS0C1，8 字节组，正反预脉冲 + 50 帧 | 样板局刷约 2.04 秒，残影明显减轻；重新编译的整包待复测 |
| `canvas-js0c1-quick.bin` | JS0C1，32 帧 | 样板换分成功，残影偏重 |
| `canvas-js0c1-full.bin` | JS0C1，仅三色全刷，每次换分约 24 秒 | 对照版 |
| `clock.bin` | **经典版（v1 基线）**：每分钟三色全刷，配合 `web/legacy/index.html` 便签入口 | 稳定性对比 / 回退 |
| `prepare.bin` | 一次性 NTAG1K 出厂配置初始化程序（仅对匹配的 1K 配置写块 `0` 与 `0x38`，保留 I²C 地址与原 NDEF） | 仅首次初始化时使用 |
| `calibration.bin` | 三色（黑白红）极性校准测试图 | 屏幕极性与朝向核对 |
| `auto-keep.bin` | **实验版**：在 `auto` 基础上启用 `FIELD_KEEP_POLL`，手机保持贴着时每秒读 `NS_REG`，仅在 RF 空闲时轮询以尝试自动续包 | 需用手机或持续载波读卡器与严格版做 ≥20 次对比；写中掉场的 BP8903 CCID 不可作准，默认不启用 |
| `canvas-keep.bin` | **实验版**：FS 画布的 `FIELD_KEEP_POLL` 自动续包构建 | FS 实验对照 |
| `canvas-nofd.bin` | 对照版：关闭 FD 门控（恢复每 2 秒轮询），仍用 PM2 | FD 接线异常或 NFC 对照 |
| `canvas-pm1.bin` | 对照版：回到 PM1 睡眠，仍用 FD 门控 | 功耗 / 走时对照 |

详细接线与刷入教程见 [../../docs/FLASHING.zh-CN.md](../../docs/FLASHING.zh-CN.md)，PM2 勘误 workaround、正确的 XDATA 保持区/链接布局（注意 `0xFF00–0xFFFF` 是 DATA 镜像，不能做缓冲）、FD 门控与 keep-poll 实验详见 [../../docs/power-and-nfc.zh-CN.md](../../docs/power-and-nfc.zh-CN.md)。

校验命令示例：

```sh
# Linux / macOS / WSL
cd releases/cc2510 && sha256sum -c SHA256SUMS.txt
```

```powershell
# Windows PowerShell
Get-FileHash .\releases\cc2510\*.bin -Algorithm SHA256
```

本次画布更新增加四款离线历法和四款海报，月历今天改为红底白字；请配套使用新版 [网页](../../web/GU440.html)。纯月历画面无时分，不执行分钟或整点定时刷新，只在首次显示、NFC 写入/校时和跨日切换时全刷。NFC 默认固件在手机离场后约 1 秒由 FD 上升沿唤醒确认，提示已由 4 秒改为 1 秒；自动续包只在 `auto-keep.bin` / `canvas-keep.bin` 中实验。

四款历法模板的「地区与节日」包也由本版严格画布固件支持：中国综合 27 条、中国全量 40 条、仅公历/仅农历、美国 16 条、日本 15 条、关闭。节日规则与 24×12 点阵随卡片写入 W25X10 槽内 `+0x1700`，改 HTML 无需重刷固件；≤9 条嵌入最后一包，10～40 条追加最多 3 个 `47 03` 资源包并在最后一包到达后重绘。`auto-keep` / `canvas-keep` 保留代码空间限制，只支持 ≤9 条的内嵌包，不支持资源分包；EFR32FG22 也暂只支持 ≤9 条的嵌入包（选「仅农历传统」或「不显示节日」）。画布重写总会切到刚擦除的另一槽，资源第 0 包再擦除槽内 `+0x1000` 配置扇区，因此 27↔40 条或切换地区包无需先清 Flash。当前严格版 `auto` 31716 B（余 28 B）、`canvas` 31152 B、`canvas-js` 31050 B、`canvas-js0c1` 31033 B；旧 `canvas-js0c1-full/quick` 为 31012/30896 B，keep 版为 31014/31578 B。实板 T10 已验证中国 27 条（3/3 ACK）和同画布改写中国 40 条（4/4 ACK，回读 0 差异），`report` `stage=04` / `timeout=0`。

`refurbish.bin` 仅供 ERASE 脚本临时运行，会清空 W25X10 整个 128 KiB 主存储区并预装历法资源，同时初始化 NFC 并清除旧 NDEF 和校时记录。不要当作时钟固件刷入。重新编译用 `sh firmware/cc2510/build.sh refurbish`。
