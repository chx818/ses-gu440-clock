# 低功耗（PM2 深睡）与 NFC 场检测（FD）门控说明

本文对应 2027-01-01 的 CC2510 固件改动（`canvas` / `canvas-js` / `canvas-js0c1*` / `auto` / `clock` 等）：

- 空闲睡眠从 **PM1**（数据手册典型 220 µA）或 JS0C1 诊断版的 **PM0**（4.3 mA）改为 **PM2**（数据手册典型 0.5 µA，最大 1 µA，实板续航仍以测量为准）；
- NFC 轮询改为 **NTAG FD 引脚（P1_1）门控**：手机在场时默认不碰 I²C，手机移开后由上升沿中断立即唤醒处理；
- 另提供**不拿开手机也自动续包**的 `FIELD_KEEP_POLL` 实验构建（`canvas-keep` / `auto-keep`），默认发布构建不启用。

> 数据手册依据：TI SWRS055G 10.2.2 / 10.2.3、SWRZ014D（CC2510 勘误 Issue 1）、DN106（SWRA162B）。
> 上板实测记录在 [refresh-notes.zh-CN.md](refresh-notes.zh-CN.md) 末尾。

## 1. 关键内存模型（先看这一节）

CC2510 的 XDATA SRAM 范围是 `0xF000–0xFEFF`，但 **PM2/PM3 不保持全部 XDATA**：

- **可保持区**：`0xF000–0xFDA1`（3490 B）；
- **掉电区**：`0xFDA2–0xFEFF`（350 B），进入 PM2 后内容会丢失；
- **`0xFF00–0xFFFF` 不是 SRAM 缓冲区**：它是 8051 内部 DATA 256 B（寄存器组、变量、**硬件栈**）的 XDATA 镜像。把数组 `__at` 到 `0xFFxx` 会覆盖栈/变量，曾导致 `pm2_init()` 返回地址被破坏、PC 跑飞。本固件任何情况下都不再把 `0xFF00–0xFFFF` 用作缓冲区。

### 显式地址布局

| 地址 | 大小 | 符号 | PM2 保持 | 说明 |
| :--- | ---: | :--- | :---: | :--- |
| `0xF000` | 4 | `host_day` | 是 | 日期/恢复标记邮箱 |
| `0xF004` | 700 | `note` | 是 | 便签 / 画布数据（`NOTE_BYTES=700`） |
| `0xF2C0` | 16 | `active` | 是 | 画布头 |
| `0xF2D0` | 7 | `geom` | 是 | 自由布局几何 |
| `0xF2E0` | 32 | `logbuf` | 是 | 诊断日志，`report` 读取地址 |
| `0xF300` | 7 | `pm2_buf` | 是 | DMA 源：`06×6, 04` |
| `0xF307` | 8 | `pm2_dma` | 是 | DMA 描述符（源 `0xF300` → 目的 `0xDFBE`） |
| `0xF310` | 2756 | `frame` | 尾部 50 B 落入掉电区 | XSEG 起点的画布缓冲；`0xFDA2–0xFDD3` 可丢 |
| `0xFDD4` | 16 | `work` | 否 | 读头草稿，使用前由 `read_header()` 重建 |
| `0xFDE4` | 16 | `check` | 否 | `mark()` 先写 `check[0]` 再使用 |

- 链接参数：`--xram-loc 0xF310 --xram-size 0xAE4`，即 `frame + work + check = 2788 B`，XSEG 链接窗口上限为 **`0xF310–0xFDF3`**（canvas/auto/keep 等实际占满 2788 B；只用 `frame` 的 clock/prepare/calibration/fast-c2 实占 `0xF310–0xFDD3`，后面 32 B 未使用）；
- `frame` 的尾部 50 B 虽会掉电，但唤醒后在任何依赖它的路径前都会重建：`render()` 的 `clear_plane/canvas_plane`、`minute_plane()` 的 `clear_plane()`、`read_header()`、`mark()`，以及 `poll_tag()` 先读头部块；
- `host[7]` 仍在 `0xFE60`：它只用于“复位→调试器写入→启动读一次”的校时邮箱，不跨 PM2 保留；`host_day` 在保持区；
- 因为 SDCC 现在只清 XSEG（`0xF310` 起），`main()` 启动时显式把 `0xF004–0xF2FF`（`note+active+geom+logbuf`，764 B）清 0，随后 `pm2_init()` 填 `0xF300–0xF30E`；
- `refurbish.c` 的 `result[32]` 位于 `0xF2E0`，与 `logbuf` 同址。

### 探针与工具配套

`logbuf` 在 `0xF2E0`。CherryDAP 源码 `projects/esp32s3/main/ccdebug/ccdebug.c` 的 `REPORT` 命令（操作码 14）指针已改为 `{0x90, 0xF2, 0xE0}`（`docs/CC2510.md` 同步），并已重编、重刷 ESP32-S3 合并镜像。旧探针仍读 `0xFE80`，会看不到新日志；`flash` / `sync` 本身不依赖 `REPORT`，但 `report` 和 `refurbish` 回执校验依赖新探针。

## 2. PM2 深睡（`firmware/cc2510/clock.c` 的 `nap()`）

### 勘误 workaround

CC2510 勘误 **Issue 1 “Part May Hang in Power Mode”** 影响 PM2 / PM3：唤醒瞬间 `SLEEP.MODE` 可能被错误置位而反复入睡。TI workaround（SWRZ014D 图 1 / DN106 图 4）要求：

- 进入时系统时钟为 HS RCOSC 13 MHz（`CLKCON.OSC=1`，`CLKSPD=TICKSPD=001`）；
- 26 MHz 晶振断电（`SLEEP.OSC_PD=1`）；
- flash cache 关闭（`MEMCTR |= 0x02`）；
- 进入 `PCON.IDLE` 前由 DMA 通道 0 向 `SLEEP` 写入 `0x06×6, 0x04`，唤醒时最后一个 `0x04` 把 `MODE` 清 0。

### 进入序列

1. **tSLEEPmin 保护**：比较 `WOREVT - WORTIME`，若 `sleep_left() < 448` tick（384 tick = 11.08 ms 最小值 + 切时钟/对齐裕量），不睡，忙等到本次 Sleep Timer 事件，下一拍再睡；
2. `SLEEP &= ~0x04` 打开高速振荡器并等 `SLEEP.HFRC_STB`；
3. `CLKCON = 0xC9`：32 kHz 低功耗 RC、HS RCOSC、系统/定时器 13 MHz，等切换完成；
4. `SLEEP |= 0x04` 断 26 MHz 晶振，`edge()` 6 次对齐 32 kHz；
5. 中止并重装 DMA ch0：`DMA0CFGH/L = 0xF3/0x07`（描述符 `0xF307`），`DMAARM=0x01`；
6. 关 flash cache → `SLEEP=0x06` → `DMAREQ=1` + `PCON |= IDLE`（内联汇编触发 DMA 写 SLEEP）；
7. 唤醒后恢复 `MEMCTR`、中止 ch0，再 `oscillator()` 切回 26 MHz 晶振和 T3CTL。

`pm2_buf` 的 7 字节与 `pm2_dma` 的 8 字节由 `pm2_init()` 从 `__code pm2_data[15]` 复制到 `0xF300` 起；描述符源地址 `0xF300`、目的地址 `0xDFBE`（SLEEP 的 XDATA 别名）、长度 7、块传输、源自增、目的固定。

## 3. NFC FD 门控（默认严格模式）

NT3H2111 的 `FD` 引脚开漏：**有 NFC 场拉低，场消失释放**，接 CC2510 的 **P1_1**。旧固件固定每 2 秒轮询，会在手机 RF 访问 NTAG 时抢 I²C，造成 Web NFC `IOError`/NAK，是多包传输时好时坏的直接原因之一。

默认 `service()` 逻辑：

- 启动时使能 P1 上升沿中断（`PICTL &= ~0x02`、`P1IFG=0`、`P1IF=0`、`P1IEN=0x02`、`IEN2|=0x10`）；`field_isr()` 清标志、清 `SLEEP.MODE`、置 `field_wake=1`；
- 每次每秒唤醒进入 `service()`：
  - `FD==1`（无场）：仅当 `field_wake`（刚离场）、距上次轮询 ≥60 s（FD 未接时的兜底），或上次失败后距上次 ≥1 s 时才 `poll_tag()`；
  - `FD==0`（有场）：默认直接返回，**绝不对 NTAG 发 I²C**；
- `poll_tag()` 返回 0/1；成功清零 `poll_fails`，失败后逐秒重试，连续失败到上限（`poll_fails>6`）后清 0，回落到 60 s 兜底；
- 手机离场上升沿立即唤醒并 `poll_tag()`（全读 49 块、stage/ack 约几十毫秒），ACK 延迟由 0–2 s 降到约 0.1 s；网页等待提示由 4 秒改为 1 秒，写包原地重试最多 2 次（150/300 ms）。
- **手机快速重连的让总线保护**：严格 FD 构建的 `poll_tag(boot=0)` 会置 `rf_guard`；`block()`、`write_block()` 与 `discover()` 每次启动 I²C 帧前检查 FD，一旦场重新出现（`FD==0`）立即放弃本轮读取 / NOR staging / ACK 写回，把总线让给手机。手机下一次断开（FD 上升沿）再重试；因为 `stage_part` 幂等，半途放弃不会破坏已写入页码。该保护只在默认严格 FD 目标启用，`NO_FD_POLL`、`FIELD_KEEP_POLL` 与 `refurbish` 不增加代码。

### 回退构建

```sh
sh firmware/cc2510/build.sh canvas          # 默认：PM2 + FD 严格门控
sh firmware/cc2510/build.sh canvas-nofd     # 关闭 FD 门控：每 2 s 轮询，仍用 PM2
sh firmware/cc2510/build.sh canvas-pm1      # 回到 PM1，仍用 FD 门控
```

## 4. “不拿开手机自动续包”实验（`FIELD_KEEP_POLL`）

JS 端本来就有自动续包逻辑：读到已 ACK 的包就立刻写下一包。严格 FD 门控在场内不轮询，所以该路径走不通；实验构建在不放弃 FD 保护的前提下，尝试在手机仍贴着时由 MCU 主动轮询。

- 编译开关：`-DFIELD_KEEP_POLL`；实验目标 `canvas-keep`（FS 画布）和 `auto-keep`（JS 自动屏）。**默认 `auto` / `canvas` 不启用**；
- `FD==0`（场内）时，每次 Sleep Timer 唤醒先调用 `rf_ns()` 读 NT3H2111 `NS_REG`（block `0xFE`，寄存器 `6`）：
  `START → SA|W → 0xFE → 0x06 → STOP → START → SA|R → 读 1 B → STOP`
  （实现里 `TAG=1; P1_4=1;` 供电、`delay(4)` 后发上述序列）；
- `NS_REG`：bit0 `RF_FIELD_PRESENT`、bit1 `EEPROM_WR_BUSY`（WR_BUSY）、bit5 `RF_LOCKED`。仅当 **bit0=1、bit1=0、bit5=0** 时执行一次常规 `poll_tag(0)`，读完清 `TAG=0`；RF 忙则跳过这一秒；
- FD 上升沿立即 poll 的原路径不变；实验只多出“场内每秒读一次 NS_REG”的尝试；
- 风险：手机若恰好撞上我们 30–50 ms 的块读窗口发 RF 命令，会收到 NAK，可能触发 `onreadingerror`；移开手机即可走 FD 上升沿恢复。`rf_ns()` 每秒开 NFC 电源也增加少量功耗；
- 文案已改为中性提示：“已写 X/N 包。移开约 1 秒后再碰，或保持贴着等它自动继续”；读取错误追加“如仍贴着可稍等，或移开重碰”；JS 自动续包逻辑本身未改；
- 验收：用手机或 CCID 读卡器连续 ≥20 次测试“不移动自动续包”，与严格 `canvas` 对比成功率；实验版不劣于严格版才考虑默认启用，否则只留可选构建。

## 5. 构建产物与尺寸

RAM 链接：普通目标 `--xram-loc 0xF310 --xram-size 0xAE4`；`refurbish` 保持 `0xF008 / 0xE38`。代码上限 31744 B（`--code-size 0x7C00`）。

| 目标 | 大小（字节） | 用途 |
| :--- | ---: | :--- |
| `canvas` | 31152 | FS 画布，默认 PM2 + FD |
| `canvas-js` | 31050 | JS 画布，默认 PM2 + FD |
| `canvas-js0c1` | 31033 | JS0C1 波形容错画布 |
| `canvas-js0c1-full` | 31012 | JS0C1 仅全刷对照 |
| `canvas-js0c1-quick` | 30896 | JS0C1 32 帧对照 |
| `auto` | 31716 | JS 自动双读，默认 PM2 + FD |
| `clock` | 10790 | 经典便签版 |
| `fast-c2` | 11859 | 历史快刷实验 |
| `prepare` | 11326 | NTAG 初始化 |
| `calibration` | 6834 | 极性校准 |
| `refurbish` | 4800 | 擦写 + 预装资源（`0xF008/0xE38`） |
| `canvas-pm1` | 31078 | PM1 对照 |
| `canvas-nofd` | 31041 | 关闭 FD 门控对照 |
| `canvas-keep` | 31014 | 场内自动续包实验（FS） |
| `auto-keep` | 31578 | 场内自动续包实验（JS 自动屏，余 166 B） |

为压回 31 KiB 上限所做的代码尺寸处理：`detect.h` 的 `identify_panel()` 直接读全局 `frame[]`（不再传 `__xdata` 指针参数）；`js_fast.h` / `pdi.h` 的循环变量 `unsigned` → `uint8_t`；`ntag.h` 的 `service()`/`rf_ns()` 使用单出口紧凑写法。`auto` 只余 28 B、`auto-keep` 余 166 B，任何公共代码增加都要先测尺寸。

节日表本身是 W25X10 的 Flash 数据，不占 RAM、不增加待机电流：最多 40 条 = 2004 B，配置区 `slot+0x1700..0x1F27` 仍在 8 KiB 槽内。画布每次重写都提交到另一枚刚 `nor_reset` 的新槽（删除了“头部相同就提前返回”的省写分支；省代码 71 B）。小包（≤9 条，≤499 B）嵌在最后一包画布 padding，随槽提交一次性写；10～40 条追加 2～3 个 kind=3 资源包，第 0 包先用 0x20 指令擦除当前活动槽的 4 KiB 扇区 `slot+0x1000..0x1FFF`（历法画布 payload 只占 `+0x100..+0x9D4`，不会碰画布），再写 `CONFIG_OFF+part*696`。中间包不触发重绘、最后一包才置 `dirty=1`。刷新时才读取规则与两枚字形，所以每多一天等常规走时逻辑不变。`auto-keep` / `canvas-keep` 不支持 kind=3，只支持 ≤9 条的内嵌路径。最终尺寸反而比初版更小：`auto` 31716 B（余 28 B）、`canvas` 31152 B、`auto-keep` 31578 B。

主机端新增 `tests/test_festival.js`：校验 7 个地区包（27/40 条等）、固定与星期规则在闰年每天命中唯一、字形 24 px 上限、≤9 条 padding 不破坏 sky 流、10～40 条资源分包重组与 kind 2/3 ACK。`tests/test_canvas.c` 增加 40 条配置末项匹配、星期规则、资源包延迟重绘与写入目标检查。

## 6. 主机与实板验收清单

主机端（每次改固件后重跑）：

- 全目标编译通过；
- 从 `.mem` / `.sym` 断言：XSEG `0xF310–0xFDF3`；`_note=0xF004`、`_active=0xF2C0`、`_geom=0xF2D0`、`_logbuf=0xF2E0`、`_pm2_buf=0xF300`、`_pm2_dma=0xF307`；`0xFFxx` 无任何符号；`auto` / `auto-keep` ≤31744；
- `test.js`、`test.c`、`test_render`、`test_canvas.js/.c`、`test_fast`、`test_schedule`、`test_detect`、`test_wave`、`test_ui`、`test_flash_one` 全过；EFR32 构建 sanity；`flash_one.py --dry-run` 各面板通过。

实板（CC2510 + GU440 JS0E1，逐页刷约 3.5 分钟/次）：

1. 重刷探针后 `flash auto.bin --drive-reset --replace`，校时；
2. 等 5–10 s `report --drive-reset`：非零日志（`0x47…`、stage 4、时间正确）；隔数秒再 report，`uptime` 差值 ≈ 间隔秒数，证明 PM2 每秒唤醒走时；
3. 屏幕正常钟面；跨分钟局刷（BUSY ~1.5 s）、跨小时全刷（~25 s）无超时（`timeout=0`、`refreshes` 递增）；
4. NFC：写多包画布，验证“移开 1 秒→再碰”收 ACK、成功率；再刷 `auto-keep` 试不移动自动续包，按标准比较；FD 验证（场在 P1_1 低、场走高）；
5. 异常时回刷 `canvas-nofd` / `canvas-pm1` 对照；可选万用表 µA 档测电池电流；CCID 到位后做 ≥20 次重复自动化统计。

### 截至 2027-01-01 15:45 的实板状态

- 主机端全过；原 JS0E1 屏失效后换装 **SE2213JS0C1**，新 `auto.bin` 自动识别 `panel_kind=0x50`（80 B），首轮/整点全刷约 39 s、分钟局刷 BUSY 2040 ms、`timeout=0`。PM2 连续 91 秒运行 `uptime=91` 与真实间隔一致，跨整点 `refreshes=3`，确认 PM2 与保持区布局正常。
- **FD 极性实测正确**：无场时 `P1=0xD7`（P1_1=1），有场时 `P1=0xD1`（P1_1=0）；场在拉低、离场上升沿唤醒的假设成立。
- **BP8903IRH CCID 结果作废**：该读卡器写 EEPROM 时会短暂掉场再恢复，导致严格版“保持连接”也出现 ACK（`logbuf[20]=0xBF`，191 次半包解析失败）；不能作为 keep-poll 验收依据，未据此改默认逻辑。
- **德卡 T10（PID_A135）有效对照**：32 位直调项目驱动 `dcrf32.dll`，`dc_init(100)=180`、固件 `AF`，`dc_card_n` 读得 7 B UID（实测 NTAG216 UID 已脱敏）。`dc_write` 对 NTAG216 不支持，改用原始 `dc_pro_commandsource`：`30 <page>` 读 16 B、`A2 <page> <4B>` 写一页。一次开场后连续 188 次页写完成整包，回读 0 差异，期间不 reset、不掉场。
- **严格版 T10 实测（加固前）**：20 包场保持不动全部 `held_ack=False`（0/20 ACK）；每包主动掉场 1.5 秒再开全部 `ack=True`（20/20），索引与跨轮事务 ID 全部正确。说明“场中零 I²C、离场 FD 上升沿处理”路径本来正确。
- **成功率加固**：严格 FD 构建加入上述 `rf_guard` 让总线检查；`auto` 31695 B、`canvas` 31131 B，仍小于 31744 B；`auto-keep` 保持 31657 B（不启用该保护）。全目标重编、主机测试、地址断言、哈希与 dry-run 均通过。
- **默认取舍**：手机每包写成功后 Web NFC 会话会断开并自动重连；场断开正好触发 FD 上升沿，严格门控无需场内每秒读 `NS_REG`/抢 I²C，空闲功耗更低、碰撞更少。因此默认继续用严格 `auto.bin`，`FIELD_KEEP_POLL` 仅保留为 `auto-keep` / `canvas-keep` 实验构建，不默认启用。实板已刷回加固后的严格 `auto.bin`，标签通过 T10 清回空 NDEF 并校时留机。
- **纯月历省电修正与实测**：旧条件用 `shown_hour != h` 判断刷新，哪怕 `month_mode()==8` 不画任何时分，也会每小时全刷一次（约 39 s/次）。现在纯月历忽略小时/分钟变化，只在首次显示、NFC 写入/校时、跨日 `check_day()` 触发时全刷；温度随这些全刷更新，不再按整点刷新。T10 写入真实纯月历单包后，把板钟设为 15:59:50 跨过 16:00，96 秒后回执 `refreshes=1`、`fast_count=0`、`stage=4`、`timeout=0`、`logbuf[12]=0x40`，确认整点没有额外刷新。
- **待真机确认**：安卓 Chrome Web NFC 多包写入成功率与“不拿开自动重连”体验；可选万用表 µA 实测。


### 截至 2027-01-01 17:32 的节日注入实板结果

- 新 `auto.bin`（31716 B，余 28 B）已重刷并校验；`canvas` 31152 B、`auto-keep` 31578 B，所有 14 个发布镜像与 `SHA256SUMS.txt` 同步。
- 德卡 T10 的逐包测试模式每次写完先主动掉场，再循环开合场直到读到 ACK（模拟手机 Web NFC 断连续传）。中国综合 27 条：3 包全部 `held_ack=True`、索引 0/1/2、回读差异 0；同一画布立即切中国全量 40 条：4 包全部 `held_ack=True`、索引 0/1/2/3、回读差异 0。后者证明第 0 包 0x20 配置扇区擦除 + 新槽轮换修复了 NOR 1→0 重写失败。
- 等全刷完成后 `report`：`stage=04`、`slot=0x6000`、`refreshes=2`、`busy_mask=7`、`timeout=0`、`logbuf[20]=0`、`flash_jedec=ef3011`；再次 `sync` 已校回 PC 时间，板上保留 40 条中国全量包（2027-01-01 应命中“元旦”）。Android Chrome Web NFC 端到端与不拿开自动续包仍待真机，未据 T10 结果把 `FIELD_KEEP_POLL` 设为默认。


### 新 FS091 板的 NT3H2111 出厂差异（2027-01-01）

新接的一块 FS091 新板在 `refurbish.bin` 阶段报 `NFC 初始化失败（2）`，主控/W25X10 已通过。临时回执读出该板 block0/0x38 为：`head[0]=04, head[10..15]=00 00 E1 11 6D 00`，`tail[8..15]=00 00 00 00 00 00 FF EE`。与旧板相比只有两处合法差异：CC 映射版本为 `1.1`（`head[13]=0x11`），AUTH0 为 `0xEE`（旧板 `0xFF`；两者均 `>0xEB`，按数据手册都关闭密码保护）。`refurbish_nfc.h` 与 `prepare.h` 已放宽为接受映射版本 `0x10/0x11`、AUTH0 `>0xEB`，其余锁位/空 NDEF/回读校验不变；重新编译后 `refurbish` 4800 B、`prepare` 11326 B。该板随后用 `tools/flash_one.py CC2510 FS` 完整刷写通过（217.4 s，32 KiB 回读通过）。
