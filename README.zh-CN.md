# GOHO SDK 中文说明

[English](README.md) · [复制给你的 AI](START-HERE.md) · [硬件与 DSP 绑定](docs/INTERFACES.md) · [移植演奏控件](docs/PORT-PERFORMANCE.md)

GOHO SDK 用来给 GOHO 模块制作自定义固件。不懂代码也可以：告诉 AI 你想要什么声音、希望旋钮和按键怎么用。

1. **先准备板子。** 新板接核心板 USB 1，进入 STM32 DFU，把 [Combo BIN](https://github.com/chenhaoyt2025/GOHO-SDK/releases/download/v0.1.0-beta.1/GOHO-BENNU-v0.4.0-B06-BL1.1.0-RAM768-DFU-COMBO-TEST.bin) 烧到 `0x08000000`。见[首次安装指南](docs/FIRST-INSTALL.md#中文)。已装兼容 GOHO Bootloader 的板子跳过此步。
2. **再生成自定义固件。** [复制起步提示词](START-HERE.md)，填入你的需求，让 AI 读完整的 GOHO SDK 仓库并编译出应用 BIN。
3. **最后上板试用。** 通过[控制板 USB 2 更新流程](docs/FIRST-INSTALL.md#中文)烧自定义应用 BIN。日常更新不要再刷 Combo。

## 第一次编译

下载 **v0.1.0-beta.1** 完整源码，进入目录。准备 Bash、GNU Make、电脑本机 C++ 编译器、
Python 3、curl，以及 **GNU Arm Embedded 10.3-2021.10（GCC 10.3.1）**。
把 `GOHO_TOOLCHAIN_PATH` 指向含 `bin/` 的 ARM 工具链目录，不要加上 `bin/` 本身。

```sh
bash scripts/test.sh
bash scripts/build.sh baseline
bash scripts/build.sh swap
bash scripts/build.sh lowpass
```

构建时从原作者固定提交取回波表源文件，校验哈希后，只在临时目录提取。
离线编译可设置 `GOHO_WAVETABLE_SOURCE` 指向同一文件。构建显示 BIN 路径、哈希和日志，不会烧录。

| 目标 | 内容 | 核验 |
| --- | --- | --- |
| baseline | 原 B06 | M5 编译产物与已验收 B06 字节一致 |
| swap | 只交换湿声左右 | M5 桌面与编译通过，匹配镜像此前上板 |
| lowpass | SHAPE 旋钮控制湿声低通 | M5 桌面与编译通过，未上板 |

做自己的效果时，先阅读绑定表，再只改 `goho_modules/bennu/dsp/user_dsp.h`，
运行 `GOHO_DSP_TAG=MYDSP bash scripts/build.sh custom`。

## 电脑环境状态

- **Mac：M5 实编通过。** 本机编译器用 Xcode Command Line Tools；
  ARM 编译器可参考 [Daisy 官方安装说明](https://docs.daisy.audio/tutorials/toolchain-mac/)。
  已验证的安装路径是 `/Library/DaisyToolchain/0.2.0/arm`。未单独验证全新 Mac 的安装过程。
- **Windows 11：待实跑。** 建议 [MSYS2 UCRT64](https://www.msys2.org/) 的 Bash、GNU Make、
  主机 C++、Python 3、curl；另装对应的 ARM 10.3-2021.10。先核对工具版本，
  工具链用无空格的 MSYS 风格路径如 `/c/arm/gcc-10.3`，再执行同样的脚本。
- **Linux：待验证。** 不把其他项目的 Linux 编译结果算到这个版本。

[Arm 旧版本安装说明](https://support.arm.com/documentation/ka005611/1-0) ·
[许可证](LICENSE) · [反馈和审查](https://github.com/chenhaoyt2025/GOHO-SDK/issues)
