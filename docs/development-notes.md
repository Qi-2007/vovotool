# 沃沃头开发文档

安装、设置和常见问题见 [README](../README.md)。维护代码时先查对应专题，再按文中列出的版本和设备判断验证结果是否适用。

## 文档索引

| 要做的事 | 从这里开始 |
| --- | --- |
| 新增功能、选择公开版或内部版、运行测试 | [功能模块指南](feature-modules.md) |
| 更新区服配置、排查版本不匹配 | [双服 7.3 适配与验证范围](dual-region-7.3.md) |
| 查 7.3 最初的国服变更和设备对照 | [国服 0.1.34 适配记录](7.3-adaptation.md) |
| 排查启动时配置丢失或一直等待连接 | [首次配置读取](#首次配置读取) |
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
| Windows 便携环境 | 项目同级的 `toolchain/` 和 `downloads/`。`setup_toolchain.py` 准备 JDK 21、Android 平台 35、Build Tools 35.0.0、NDK r27c 和编译用的 libxposed 102.0.0。 |
| Windows CI | `--system-sdk` 从 `JAVA_HOME` 和 `ANDROID_HOME` 读取 JDK 和 SDK。Xposed API 用 `python tools/setup_toolchain.py --xposed-only` 准备。 |
| Linux | `python3 tools/build_linux.py` 沿用 `VOVOTOOL_TC`，默认目录为 `~/work/toolchain-linux`。目录包含 `android-15/`、`android-35/android.jar` 和 `android-ndk-r27c/`。用 `python3 tools/setup_toolchain.py --xposed-only` 获取编译依赖。`--skip-native` 仅供验证 Java 和资源，生成的 APK 不含原生库。 |

构建会检查两份区服配置与生成的头文件是否同步。输出保存在 `dist/`。本地构建使用 `signing/debug.keystore`，缺失时自动生成开发密钥。覆盖安装前请对照[签名说明](../README.md#github-自动编译)。替换图标时更新根目录的 `logo.png`，再运行 [generate_icons.ps1](../tools/generate_icons.ps1) 生成各密度资源。

## 首次配置读取

[现代入口](../app/src/modern/java/com/qi/vovotool/XposedEntry.java) 与[兼容入口](../app/src/legacy/java/com/qi/vovotool/XposedEntry.java) 共用 [ModuleHooks](../app/src/main/java/com/qi/vovotool/ModuleHooks.java)。游戏主进程取得应用上下文后加载原生库并调用 `FeatureRegistry.loadInitial`。应用刚启动时只尝试读配置。游戏界面恢复后，[CaptureController](../app/src/main/java/com/qi/vovotool/CaptureController.java) 约每秒读取一次配置，并上报运行状态。

如果日志出现 `Failed to find provider info for com.qi.vovotool.config`，先检查是否只有设备重启后的第一次启动失败。系统的跨应用可见性限制可能让游戏暂时找不到配置服务。此时游戏通过无界面的 `ConfigurationBootstrapActivity` 恢复配置 URI 读取授权，随后由轮询重读。两次唤起至少间隔 5 秒，`Application.attach` 阶段不会消耗这次重试机会。

**验证冷启动时，先不要打开沃沃头或调用诊断接口。** 两者都会启动配置服务，可能掩盖问题。

1. 重启设备后，确认 `adb shell pidof com.qi.vovotool` 没有输出。
2. 直接启动游戏，先用 `adb shell dumpsys activity providers` 检查游戏是否已连接配置服务。
3. 确认游戏仍在前台，再查看上报时间和配置。已经取得 root 权限的调试终端可以执行下列只读查询。

```powershell
adb shell content call --uri content://com.qi.vovotool.config/state --method diagnostics
```

2026-11-22 在 Lenovo TB710FU、Android 15、ZUI 上验证过这条流程。游戏保持前台，`state` 前两项为 `[2, 2]`，触控板服务已就绪，图形配置为 2080×1300、120 FPS 上限，待重启标记为 0。实际帧率需另行测量。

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
