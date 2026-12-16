# ESP32-C3 空气质量监测（ESPHome）

ESPHome 固件配置仓库，可用 **GitHub Actions 自动构建**，也可本地编译。

| 配置文件 | 说明 | 硬件 |
| --- | --- | --- |
| `air-monitor.yaml` | 固件：PM2.5/PM10/甲醛/温湿度 + OLED 三页轮播 + Web 服务器 | ESP32-C3 + PMS5003ST + SH1106 128x64 |

- ESPHome 版本：**2026.8.2**（CI 与本地保持一致）
- 平台：`esp32-c3-devkitm-1`，framework `esp-idf`（验证 GitHub HTTPS 证书）

## 引脚接线（air-monitor.yaml）

| 功能 | 引脚 |
| --- | --- |
| PMS5003ST SET/SLEEP 控制 | GPIO3 |
| PMS5003ST UART（ESP RX / TX） | GPIO4 / GPIO5 |
| OLED I2C SDA / SCL | GPIO6 / GPIO7 |

> 注意：ESP32-C3 的 GPIO2 / GPIO8 / GPIO9 是 strapping 引脚，尽量避免用作 I2C。

## 已有设备：保留原来的 Wi‑Fi

旧固件把主 Wi‑Fi 的 SSID 和密码编译进固件，直接刷没有凭据的公开版不保证联网。先做一次本地迁移：

1. 在可信电脑上复用原来编译设备的 `secrets.yaml`（保持 `wifi_ssid` 和 `wifi_password` 不变）。文件已被 Git 忽略，不要上传，也不要把迁移固件传到公开仓库。
2. 备份旧的可用 OTA 固件，确认 USB 串口可用。在原局域网内，用现有 ESPHome OTA 路径推送一次迁移版；不要擦除整片闪存或写入 factory 镜像。

   ```sh
   esphome run air-monitor-bootstrap.yaml --device <设备原来的局域网IP>
   ```

3. 迁移版用 ESPHome 的 `wifi.configure(save: true)` 将同一组凭据写入设备闪存。确认设备连回原网络、重启后仍能访问，检查网页、OLED 和传感器显示。之后才用不含密码的通用版验证 OTA。
4. 没有旧 `secrets.yaml` 时，不能把旧固件的编译时凭据当作已保存在闪存里的配置。可走 USB 串口 Improv，输入原来的 SSID 和密码；不用更换路由器密码。

本项目的通用版保留局域网 ESPHome OTA，但不广播旧版的应急热点。失联可用 USB 串口 Improv 重新配同一 Wi‑Fi；先核对板上 USB 口支持所配置的 `USB_SERIAL_JTAG`。仅接 USB–UART 桥的板可在本地按接线将 logger 改为 `UART0` 后恢复。不要为恢复网络随意执行整片擦除。

**安全提醒：**旧的公开构建流程会把构建时的 Wi‑Fi 配置编译进固件（即使源码用了 GitHub Secrets）。若曾以真实密码构建并上传产物，请把该密码视为可能已暴露，检查旧 Release/Artifacts 并考虑更换。新的公开构建不读取设备密码。此项目的网页和既有 LAN OTA 未增加认证，请仅放在可信局域网，不要对公网开放。

## 网页设置采样频率

- **PMS Cycle Interval**：两次唤醒之间的间隔，2–60 分钟，默认 3 分钟。
- **PMS Sample Window**：预热完成后发布数据的时间，5–60 秒，默认 10 秒。
- **PMS Continuous Sampling**：默认关闭；开启后预热完成即持续采样，风扇不进入定时休眠，暂不使用周期和窗口设置。关闭后恢复定时采样。
- **PMS Monitoring**：关闭后停止监测并休眠，优先级高于持续采样；重新打开先预热。设置保存在设备中，间隔/时长调整从下一轮生效。
- 传感器醒来后至少预热 30 秒；预热读数不发布。默认每 180 秒醒一次，预热 30 秒、采样 10 秒，其余约 140 秒休眠。网页会标记当前阶段，预热或休眠时仍显示上次采样值。低频可能漏掉短时间污染峰值；实际寿命变化没有实测。
- 暂停只影响传感器，ESP32、网页、Wi-Fi 和更新检查继续运行。网页的 **Device Uptime** 和 **Last Reset Reason** 用于区分重启和读数暂不更新；Wi-Fi/API 的定时重启均关闭。
- 仅控制 GPIO3 的 SET 睡眠，不切断传感器供电。甲醛通道原样保留，没有更改其校准或固定读数行为。

## GitHub 自动升级

- 设备每小时经 HTTPS 检查 GitHub Releases 里的 `air-monitor-ota-v2.json`。只自动安装比当前版本新的正式版，拒绝旧版本、相同版本和预发布版本。网页的 **Automatic GitHub Updates** 开关可以暂停自动安装。
- 只下载 ESP32-C3 应用 OTA 镜像，不写 Bootloader、分区表或 NVS。ESPHome 校验固件 MD5；Release 附 SHA256，供离线复核。TLS 校验开启；MD5 不当作签名。
- 未联网、Release 尚无该 manifest、下载失败或校验失败时，不会安装新的镜像。真机能否通过 bootloader 自动回滚，取决于旧设备的 bootloader，尚不能靠编译结果确认。
- PR 和普通分支推送只测试，不发布。把 `release-version.txt` 提升到一个比当前正式版更新的版本（例如 `1.1.0`），经审核合入 `main` 后，CI 会先测试和编译，再为该提交创建标签和正式 Release。也支持已在 `main` 的提交上手动推送新稳定标签。只有 OTA 文件、清单和校验文件齐全，才设为 Latest。不要重用旧版本号。
- 发布后，已经迁移的设备若打开自动更新，将在之后的检查中安装。迁移版固件带 Wi‑Fi 密码，只在本地保留，不应作为 Release 附件。

不带凭据的通用版本地编译（不刷机）：

```sh
python3 -m venv .venv && source .venv/bin/activate
pip install esphome==2026.8.2
esphome compile air-monitor.yaml
```

首台设备验收：迁移后重启并确认联网 → 在备有 USB 恢复手段的测试设备上验证新版安装 → 再重启确认原 Wi‑Fi、OLED、网页和传感器 → 确认同版本不重复安装。不要直接在生产设备上首测。

## 网页 OTA、屏幕语言和历史图

- 升到 v1.2.0 后，网页用户名是 **air**。开机前两分钟，OLED 会周期显示 Web login，把下面两行各 8 位连起来输入（没有空格）。密码由设备随机生成并保存在本机 NVS；不是 Wi‑Fi 密码，也不会随固件发布。忘记时正常重启取回。网页是局域网 HTTP + Digest，不要向公网开放。
- 首页点 **网页 OTA**，选择对应 ESP32‑C3 的 `.ota.bin`，不要选择 factory 整包。上传成功后页面等待新的启动标记再返回设备首页，不会因为一次短暂联网中断误报升级成功。保留 GitHub 自动更新和 ESPHome 原生 LAN OTA 用于恢复。
- **OLED 中文 (English off)** 开关切换 OLED，不改变网页语言，设置在重启后保留。
- **历史曲线** 显示温度、相对湿度和 PM2.5。设备完成 SNTP 对时后，每小时记录第一份有效数据，最多滚动保留 180 天；可看最近 24 小时、7 天的小时值，以及 180 天的日均值。暂停、未对时、离线断电期间没有有效记录就留空，不会补写旧值。日桶按 UTC 划分。图表可离线查看，记录随设备保存在 NVS，不依赖浏览器、云端账户或额外分区。

### 实时读数与网页密码

- 首页的实时卡片每五秒查询设备已有读数，不依赖内嵌网页或实时事件连接。未采样时显示占位；传感器暂停、休眠或预热时标记为上次读数。原 OLED 和采样设置在「设备设置」。
- 「密码设置」可修改 `air` 的密码（8–16 位字母、数字、短横线或下划线），也可开启「免密查看实时读数和历史」。免密只开放读数、历史和它们需要的只读接口；改密码、设备设置和网页 OTA 仍要登录。
- 新密码保存在本机，改完用新密码登录；浏览器如果记着旧密码，可开无痕窗口。设备重启后前两分钟的 OLED 登录页显示当前密码。仅在可信局域网使用，网页不应开放到公网。
