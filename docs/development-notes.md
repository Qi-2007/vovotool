# 沃沃头开发文档

安装、设置和常见问题见 [README](../README.md)。维护代码时先查对应专题，再按文中列出的版本和设备判断验证结果是否适用。

## 文档索引

| 要做的事 | 从这里开始 |
| --- | --- |
| 新增功能、选择公开版或内部版、运行测试 | [功能模块指南](feature-modules.md) |
| 更新区服配置、排查版本不匹配 | [双服 7.3 适配与验证范围](dual-region-7.3.md) |
| 查 7.3 最初的国服变更和设备对照 | [国服 0.1.34 适配记录](7.3-adaptation.md) |
| 排查首次同步、配置丢失或后台唤起 | [首次配置读取](#首次配置读取)、[后台通信与诊断](#后台通信与诊断)、[冷启动检查](#冷启动检查) |
| 排查输入、指针、地图手势和镜头速度 | [键鼠与触屏](input.md) |
| 区分渲染尺寸、输出缓冲和照片尺寸 | [图形与拍照](graphics.md) |
| 排查 HyperOS 上的 60 FPS 限制 | [系统帧率](system-fps-unlock.md) |
| 核对快捷键、合成台、派遣、日委状态 | [便携功能](portable-tools.md) |
| 检查 UID、角色显示、切换和页面行为 | [界面与角色回归](feature-regression.md) |
| 检查国服扫码、登录弹窗与再次登录 | [扫码登录](qr-login.md) |

## 构建环境

使用 Python 3.11 或更高版本。Windows 首次构建见 [本地编译](../README.md#本地编译)。构建入口是 [tools/build.py](../tools/build.py)，公开版与内部版的源码选择由 [tools/edition.py](../tools/edition.py) 管理。

| 环境 | 工具链 |
| --- | --- |
| Windows 便携环境 | 项目同级的 `toolchain/` 和 `downloads/`。`setup_toolchain.py` 准备 JDK 21、Android 平台 35、Build Tools 35.0.0、NDK r27c 和 [libxposed 102.0.0 的编译及运行依赖](feature-modules.md#xposed-接口与依赖)。 |
| Windows CI | `--system-sdk` 从 `JAVA_HOME` 和 `ANDROID_HOME` 读取 JDK 和 SDK。用 `python tools/setup_toolchain.py --xposed-only` 准备 libxposed 依赖。 |
| Linux | `python3 tools/build_linux.py` 沿用 `VOVOTOOL_TC`，默认目录为 `~/work/toolchain-linux`。目录包含 `android-15/`、`android-35/android.jar` 和 `android-ndk-r27c/`。用 `python3 tools/setup_toolchain.py --xposed-only` 获取 libxposed 依赖。`--skip-native` 仅供验证 Java 和资源，生成的 APK 不含原生库。 |

构建会检查两份区服配置与生成的头文件是否同步。输出保存在 `dist/`。本地构建使用 `signing/debug.keystore`，缺失时自动生成开发密钥。覆盖安装前请对照[签名说明](../README.md#github-自动编译)。替换图标时更新根目录的 `logo.png`，再运行 [generate_icons.ps1](../tools/generate_icons.ps1) 生成各密度资源。

## 首次配置读取

**首次安装或从旧版升级到 0.1.42 后，先启用模块并勾选游戏，再打开一次沃沃头。** 设置同步成功后，可以直接启动游戏。更新 APK 前已启动游戏的，需完全退出游戏后重新启动。

1. [VovoApplication](../app/src/main/java/com/qi/vovotool/VovoApplication.java) 在框架服务绑定和本地设置变化时同步两个区服。国服使用 `settings_cn` 组，国际服使用 `settings_os` 组。每组的 `config_v1` 是单个 JSON 字符串，保存该区服的完整有效配置。
2. [RemoteSettings](../app/src/main/java/com/qi/vovotool/RemoteSettings.java) 在注入进程中注册只读监听器，然后读取并校验配置。游戏按包名选择区服，`FeatureRegistry.loadInitial` 应用初始设置。[CaptureController](../app/src/main/java/com/qi/vovotool/CaptureController.java) 在游戏恢复和收到变更通知时应用更新。国服扫码登录和 PowerKeeper 也直接读取框架配置。
3. 如果首页一直提示「尚未同步设置」，确认框架已启用模块并支持 [RemotePreferences](feature-modules.md#xposed-接口与依赖)。如果提示「同步失败」，设置仍保存在本机，检查框架服务并重新打开沃沃头。游戏日志出现 `No remote configuration yet` 或 `Invalid remote settings` 时，先完成同步，再重启游戏。缺失或无效的配置不会触发后台唤起。

## 后台通信与诊断

游戏按区服判断是否调用 [ConfigProvider](../app/src/main/java/com/qi/vovotool/ConfigProvider.java) 的 `exchange`。以下开关相互独立，默认均关闭。

| 运行状态上报 | 触控板兼容 | 游戏与沃沃头的通信 |
| --- | --- | --- |
| 关 | 关 | 不调用 `exchange`。日委奖励提示如需定时检查，只在游戏进程内处理。 |
| 开 | 关 | 游戏界面加载后约每秒上报一次运行状态，接收当前区服的一次性请求。 |
| 关 | 开 | 只请求触控板代理连接信息，不采集或显示游戏运行状态。 |
| 开 | 开 | 在同一次通信中上报状态并获取触控板代理连接信息。 |

开发者模式下，在 **管理 → 实验功能 → 运行状态上报** 手动开启上报后，首页和各功能页才显示游戏状态，红圈操作也随之显示。关闭上报、退出开发者模式或切换区服会清空旧状态和待处理请求。**管理 → 操控 → 触控板兼容** 仅控制触控板服务，首次启用需授予 root 权限。

只有开启上表至少一项且游戏窗口有焦点时，才允许无界面的 `ConfigurationBootstrapActivity` 介入。它用于在 Provider 通信失败后恢复访问授权，或在系统拒绝触控板服务后台启动时重试。两次尝试至少间隔 5 秒。

应用自身和 root 仍可调用 `diagnostics`。下面的命令要求 adb shell 已有 root 权限。查询会启动沃沃头进程，关闭上报时不会主动采集游戏状态。

```powershell
adb shell content call --uri content://com.qi.vovotool.config/state --method diagnostics
```

## 冷启动检查

以下为 0.1.42 的实机验收步骤。旧版的测试结果不覆盖本次通信方式。

1. 在待测区服关闭上面两个开关，保存一项容易辨认的设置，确认已同步。重启设备，解锁后先不要打开沃沃头或调用诊断接口。
2. 用 `adb shell pidof com.qi.vovotool` 确认沃沃头进程未运行。直接启动游戏，检查已保存的设置是否生效，再次检查进程。预期游戏读取设置时不会启动沃沃头。
3. 分别测试仅开启上报、仅开启触控板、两者都开启的情况，按上表核对。先记录进程情况，再打开沃沃头或查询诊断。检查上报时确认首页选中的区服与游戏一致。

## 旧版迁移

0.1.1 修复了早期配置服务的可见性问题。0.1.7 于 2026-11-14 把应用从 `io.github.giinput` 更名为 `com.qi.vovotool`，配置服务随之改名。两个包在 Android 上属于不同应用，旧包设置不会自动迁移，需为新包重新启用模块和作用域。触控板辅助还需单独授权。

当时只核验了包结构、入口、签名和 16 KB 对齐，没有安装或迁移设备数据。该版 `versionCode` 为 8，APK 为 877,297 字节，SHA-256 为 `f9cec68f1219a81155a298ab6662d70498a0bba06ca4989f8d51380013e18d0c`。同一包名下的区服设置迁移见[双服记录](dual-region-7.3.md)。

## 参考

- [LSPosed Native Hook API](https://github.com/LSPosed/LSPosed/wiki/Native-Hook)
- [Android 自动应用可见性：URI 权限](https://developer.android.com/training/package-visibility/automatic)
- [Android View 指针捕获](https://developer.android.com/reference/android/view/View#requestPointerCapture())
- [Linux uinput 接口](https://docs.kernel.org/input/uinput.html)
- [Fufu UID 隐藏参考](https://github.com/FufuLauncher/FufuLauncher.UnlockerIsland/blob/ccc78e452e8534460d74fbc47e3ed1203d77da4c/FufuLauncher.UnlockerIsland/HideUI/HideUI.cpp)
- [FufuLauncher.UnlockerIsland 切换入口参考](https://github.com/FufuLauncher/FufuLauncher.UnlockerIsland/blob/ccc78e452e8534460d74fbc47e3ed1203d77da4c/Core/Hooks.cpp)
