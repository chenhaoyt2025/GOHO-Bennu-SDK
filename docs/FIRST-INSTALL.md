# First install / 首次安装

[中文](#中文) · [English](#english)

## 中文

**适用范围：**兼容此镜像的 GOHO H743 核心板，配 RAM768 Duo（USB 2 更新口）。已装兼容 GOHO Bootloader 的板子直接跳到步骤 2。不要给其他型号或 USB1 更新版 EX 刷这个 Combo。

### 1. 初装：GOHO 核心板上的 USB 1 → STM32 系统 DFU

1. 下载 [Combo HEX](https://github.com/chenhaoyt2025/GOHO-SDK/releases/download/v0.1.0-beta.1/GOHO-BENNU-v0.4.0-B06-BL1.1.0-RAM768-DFU-COMBO-TEST.hex)。内含 GOHO Bootloader 1.1.0（RAM768 Duo）和 Bennu 0.4.0-B06。使用数据线接**核心板上的 USB 口（USB 1）**，不是控制板的 USB 2。
2. 让核心板进入 **STM32 系统 DFU**。若板上有 BOOT0/BOOT 和 RESET，保持 BOOT0 置为启动状态时复位，复位后恢复 BOOT0；若已经在运行支持此功能的 GOHO 固件，可以按 U2 请求系统 DFU。进入后电脑应看到 STM32 DFU 设备；看不到就不要开始烧录。
3. 打开 [STM32CubeProgrammer](https://www.st.com/content/st_com/en/stm32cubeprogrammer.html)，选 USB、刷新并连接正确的 DFU 设备。在 Erasing & Programming 载入 HEX，使用文件自带地址，启用写入后校验，**不要选全片擦除**。如果改用 [Combo BIN](https://github.com/chenhaoyt2025/GOHO-SDK/releases/download/v0.1.0-beta.1/GOHO-BENNU-v0.4.0-B06-BL1.1.0-RAM768-DFU-COMBO-TEST.bin)，起始地址必须是 `0x08000000`。
4. 校验通过后，确保 BOOT0 已恢复普通启动，再复位启动 Bennu。镜像覆盖 Bootloader 和应用，不包含校准/用户数据扇区 `0x081E0000–0x081FFFFF`。既有用户日常不刷 Combo。

### 2. 日常开发：控制板 USB 2 → CDC → 虚拟磁盘

1. 板子正常供电；电脑接**控制板上的 USB 2**。在 Bennu 的 CDC 串口发一行 `XXX`（回车），等待串口消失并出现 GOHO 虚拟磁盘。
2. 只把 SDK 编好的**应用 BIN**写到更新盘，一次只写一个。**不要复制 Combo HEX/BIN。** 等更新完成、应用重启、CDC 重新枚举后，发 `status` 核对版本，再跑测试。超时或版本不符就停下来检查，不连续盲刷。
3. 自动化顺序：编译 → 确认目标设备 → CDC 发 `XXX` → 等更新盘 → 写应用 BIN → 等串口回来 → `status` 验版本 → 自动测试。应用起不来或没有 CDC 时，这条自动路径不能用；先用 U1 进入更新盘（如果可用），否则回核心板 USB 1 的系统 DFU 恢复。

## English

**Scope:** Compatible GOHO H743 core board with the RAM768 Duo loader (USB 2 updates). If a compatible GOHO Bootloader is already installed, skip to step 2. This image is not for another board or the USB1-update EX variant.

1. **First install, core-board USB 1 (STM32 system DFU):** Download the [Combo HEX](https://github.com/chenhaoyt2025/GOHO-SDK/releases/download/v0.1.0-beta.1/GOHO-BENNU-v0.4.0-B06-BL1.1.0-RAM768-DFU-COMBO-TEST.hex). It contains GOHO Bootloader 1.1.0 RAM768 Duo and Bennu 0.4.0-B06. Connect directly to the core board USB port, not the control-board USB 2. If the core board exposes BOOT0/BOOT and RESET, assert BOOT0 during reset and release it afterward. A supported running GOHO app can also request the system DFU with U2. Once the STM32 DFU device appears, connect over USB in [STM32CubeProgrammer](https://www.st.com/content/st_com/en/stm32cubeprogrammer.html), load the HEX, and program with verification. Do not use full-chip erase. The alternative [Combo BIN](https://github.com/chenhaoyt2025/GOHO-SDK/releases/download/v0.1.0-beta.1/GOHO-BENNU-v0.4.0-B06-BL1.1.0-RAM768-DFU-COMBO-TEST.bin) must start at `0x08000000`. Restore BOOT0 to normal boot before resetting. The image excludes the settings sector `0x081E0000–0x081FFFFF`.
2. **Day-to-day, control-board USB 2 (CDC → virtual disk):** Power the board normally. Send `XXX` followed by Enter on Bennu's CDC port and wait for the GOHO disk. Copy only the SDK-built **application BIN** to the disk, one at a time; never copy the Combo. Wait for the app and CDC to reappear; send `status` to verify the version before running tests. Automation follows the same steps and stops on a timeout or version mismatch. If the app or CDC is unavailable, use U1 if the updater is reachable, or return to core-board USB 1 system DFU to recover.

## SHA-256

These are the existing December 16 test images, unchanged from the [GOHO firmware repository](https://github.com/chenhaoyt2025/GOHO-firmware/tree/0aba48932e0c5f82ccb90e2399ea4d7a9f7b53b6/bennu/dfu-combo). The HEX and BIN were checked byte-for-byte; that check is not a fresh-board test.

| File | SHA-256 |
| --- | --- |
| Combo HEX | `58c012b7cb5ad1df435241e6619ce59e0d5437caca4adf029fae5ad9933f40bb` |
| Combo BIN | `932eedcf92f3df486b47f49571261be857da3bf1fcfcd31c6333fe3617eed0c6` |
