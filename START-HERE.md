# Copy this prompt / 把这段话给你的 AI

**先准备板子，再复制提示词。** 新板先接核心板 USB 1，在 STM32 DFU 下刷 Combo BIN；已经装好兼容 Bootloader 的板子跳过。见[首次安装指南](docs/FIRST-INSTALL.md#中文)。

**Prepare the board first, then copy a prompt.** Flash the Combo BIN in STM32 DFU through core-board USB 1 before using the SDK on a new board. Skip if a compatible bootloader is already installed. See the [first-install guide](docs/FIRST-INSTALL.md#english).

> 我不会写代码。请完整下载 https://github.com/chenhaoyt2025/GOHO-SDK
> 的 v0.1.0-beta.1。读中英文 README、板级绑定说明和两份例程。
> 确认我的系统和 CPU 架构，按官方说明准备缺失的固定版本工具，然后跑桌面测试、编译 baseline 并核对 SHA-256。
> 我想要的模块是：【在这里用普通话描述声音和希望哪个旋钮、按键或 CV 控什么】。
> 从只替换湿声 DSP 的入口实现，保留板载混响、干湿比、USB、校准和更新流程。
> 最后告诉我改了哪些文件、实际产出的 BIN 路径、版本、SHA-256、测试结果与没验证的部分。
> 没有我另行要求，不要连板或烧录。

> I don't write code. Get the complete v0.1.0-beta.1 release of
> https://github.com/chenhaoyt2025/GOHO-SDK. Read the README, interface
> guide, and examples. Detect my OS and CPU; follow the official guides for
> missing pinned tools. Run the host tests and confirm the baseline BIN hash.
> Build this module: [describe the sound and what each control should do].
> Change only the wet DSP and its control bindings. Keep the board features,
> reverb, USB and update procedure. Report result, BIN location, version, hash,
> actual tests and any unverified items. Do not connect or flash hardware unless
> I explicitly ask.
