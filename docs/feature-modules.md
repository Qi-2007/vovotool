# 功能模块指南

公开功能的 Java 代码在 [features](../app/src/main/java/com/qi/vovotool/features/) 目录，沿用
`com.qi.vovotool` 包和包内可见性。原生实现位于 [cpp](../app/src/main/cpp/)，JNI 适配层位于
[cpp/jni](../app/src/main/cpp/jni/)。所有原生功能仍由同一个 `module.cpp` 编译，共用一次加载、版本检查和输入上下文。

## 查找功能

表中 Java 名称省略 `Feature.java`，原生文件名省略 `.hpp`。有些功能共用原生接口，纯 Java 服务不需要额外的原生文件。

| 功能 | Java | C++ |
| --- | --- | --- |
| PC 界面、键盘、指针 | PcInput、Keyboard、PointerCapture | pc_input、keyboard、pointer_capture |
| 焦点保护、触控板 | FocusGuard、Touchpad | focus_guard、touchpad 和独立代理进程 |
| 镜头速度、触屏、地图鼠标 | LookSensitivity、TouchLook、MapMouse | look_sensitivity、touch_look、map_mouse、menu_mouse_drag、menu_mouse_tap |
| 合成、日委、派遣 | Crafting、DailyClaim、Expedition | crafting、map_resin、daily_claim、handbook_daily、expedition、map_expedition |
| 自动拾取 | AutoPickup | auto_pickup |
| UID、队伍读条、传送 | UidVisibility、TeamLoading、TeleportAnimation | uid_visibility、team_loading、teleport_animation |
| 快速调整时间 | ClockSpeedup | clock_speedup |
| 角色虚化 | AvatarFade | avatar_fade |
| 隐藏伤害跳字、禁用水下遮罩、禁用镜头碰撞处理、禁用攀爬镜头回正 | DamageText、UnderwaterMask、CameraCollision、ClimbRecenter，共用 GraphicsToggle | damage_text、underwater_mask、camera_collision、climb_recenter |
| 视场角、事件镜头、雾 | Fov、EventCamera、Fog | fov、event_camera、fog |
| 图形总设置、分辨率、帧率、特效、植被 | Graphics、Resolution、FrameRate、Effects、Vegetation | graphics、resolution、frame_rate、effects、vegetation、particle_resolution、vulkan_renderer |
| 图像读回、渲染诊断 | Photo、RenderProbe | photo、render_probe |
| 国服扫码登录、系统帧率策略 | QrLogin、SystemFps | 纯 Java，分别使用 QrLoginBridge 和 SystemFpsUnlock |

多个图形控件由 `GraphicsSettings` 统一校验并一次保存。键盘处理器绑定到当前 Activity，其余功能由
[FeatureRegistry](../app/src/main/java/com/qi/vovotool/features/FeatureRegistry.java) 创建。注册顺序决定同一分类内的控件顺序。

## 添加公开功能

1. 参考 [FogFeature](../app/src/main/java/com/qi/vovotool/features/FogFeature.java)，在同一目录写一个 `Feature` 子类，在注册表构造函数中注册。简单的本地设置只需实现 `build`。带快捷键的操作可以继承 `ShortcutFeature`。
2. **持久设置** 在 `write` 中读取当前区服的 `config.prefs`，按需用 `Settings.effective` 判断功能等级，再用 `config.put` 写入有效值。`FeatureRegistry.config` 返回 [GameConfig](../app/src/main/java/com/qi/vovotool/GameConfig.java)。[FeatureConfig.COLUMNS](../app/src/main/java/com/qi/vovotool/features/FeatureConfig.java) 列出 42 个公共必填键，允许添加扩展键，键名不能重复。游戏启动及收到配置变更通知时调用 `apply`，按键名取值。
3. **运行状态** 通过 `FeatureState` 回传整数数组。指定唯一名称、长度和采集函数，通过构造函数传给 `super`。用 `FeatureUi.reportStatus` 或 `reportOnly` 创建默认隐藏的状态控件，在 `refresh` 中读取校验后的值。功能本身应能在关闭上报时正常应用设置。
4. **一次性请求** 在 `localCall` 处理来自应用自身或 root 的命令，未识别时返回 `null`。通过 `commands` 把待执行的请求放入本次 `exchange` 的返回值，游戏端通过 `applyCommands` 接收，应用端在 `clear` 中清理。代理端口、令牌和临时请求均不写入持久设置。上报和触控板各自的启用条件见[后台通信与诊断](development-notes.md#后台通信与诊断)。
5. 需要原生实现时，在 [features.hpp](../app/src/main/cpp/features.hpp) 引入对应头文件，按需接入初始化或更新函数。现有 JNI 声明保留在 `NativeBridge.java`，实现按功能拆到 `jni/` 并由 `jni/exports.hpp` 引入。新增 JNI 也可以在功能类内声明，导出名须与声明类匹配。

界面、配置提供者、启动配置和运行中的控制器各有独立的注册表实例。避免在静态变量里保存 Activity、控件或某个区服的偏好对象。构造函数不应调用 JNI，设置进程也会创建功能对象。

## 构建版本

`python tools/build.py` 默认构建公开版，等价于 `python tools/build.py --edition public`。Linux 脚本 `tools/build_linux.py` 支持相同选项。公开版编译 `app/src/main/java` 和 `app/src/modern/java`，构建脚本在构建目录生成空的 `EditionFeatures.register`。

在内部仓库中运行 `python tools/build.py --edition internal`。内部编译中间文件放在 `build/internal/`，APK 文件名带 `-internal`。两个版本沿用相同包名，无法在同一用户下并排安装。覆盖安装切换版本后，先打开一次沃沃头同步已有设置，再重新启动游戏。

本地构建可用 `--keystore` 指定已有的项目签名文件，避免在两个工作区复制密钥。GitHub Actions 仅在私有仓库且检出内部入口时构建内部预览包，沿用临时签名。公开仓库始终构建公开版。

| 内部仓库相对路径 | 用途 |
| --- | --- |
| `app/src/internal/java/com/qi/vovotool/InternalFeatures.java` | 同包的 `static void register(FeatureRegistry registry)`，调用 `registry.register(...)` |
| `app/src/internal/cpp/internal.hpp` | 在现有匿名命名空间内引入，定义 `internal::install(P)` 和 `internal::update(P)`，无原生操作时可为空函数 |
| `app/src/internal/cpp/internal_jni.hpp` | 在全局作用域引入，仅放扩展导出，无 JNI 时可为空文件 |
| `app/src/internal/profiles/` | 每个区服一份与公共配置同名的增量 JSON，提供额外字段和校验组 |

公开构建只使用公共源码与 [profiles](../profiles/) 中的配置。内部构建额外检查三份入口和两份增量配置。增量配置的包名、版本、架构、Build ID 和 SHA-256 必须与对应区服一致，只允许追加字段和校验组。

在内部仓库运行 `python tools/generate_profile.py --edition internal --check`，可检查公共头文件并生成 `build/internal/generated/internal_profile.hpp`。即使在内部仓库，提交的 `app/src/main/cpp/profile.hpp` 也只包含公共数据。生成的内部头文件和 Java 注册入口留在构建目录，修改源文件后重新生成即可。

## Xposed 接口与依赖

从 0.1.42 起，公开版和内部版共用[现代入口](../app/src/modern/java/com/qi/vovotool/XposedEntry.java)。[模块元数据](../app/src/modern/resources/META-INF/xposed/)声明 `minApiVersion=101` 和 `targetApiVersion=102`。框架还需提供 `PROP_CAP_REMOTE`，供模块使用 `RemotePreferences`。

[tools/edition.py](../tools/edition.py) 固定三项 libxposed 依赖的版本和校验值。

| 依赖 | 编译与运行方式 |
| --- | --- |
| [api 102.0.0](https://central.sonatype.com/artifact/io.github.libxposed/api/102.0.0) | 仅参与编译，运行时由框架提供 |
| [service](https://github.com/libxposed/service) 和 `interface` 102.0.0 | 两者都打进 APK。[清单](../app/src/main/AndroidManifest.xml)显式声明 `VovoApplication` 和 `io.github.libxposed.service.XposedProvider`，后者的 authority 为 `com.qi.vovotool.XposedService` |

已有 Windows 工具链时，可单独准备这三项依赖再构建。

```powershell
python tools/setup_toolchain.py --xposed-only
python tools/build.py
```

入口在 `onModuleLoaded` 记录进程名，在 `onPackageReady` 取得类加载器并向 [ModuleHooks](../app/src/main/java/com/qi/vovotool/ModuleHooks.java) 提供远程配置读取方法。业务类通过 [HookBridge](../app/src/main/java/com/qi/vovotool/HookBridge.java) 注册回调。原生入口是 `libgipc.so` 中的 `native_init`。模块保留进程级原生状态，未启用热重载。参阅[官方迁移说明](https://github.com/LSPosed/LSPosed/wiki/Develop-Xposed-Modules-Using-Modern-Xposed-API)和 [API 102 兼容性变更](https://libxposed.github.io/api/io/github/libxposed/api/XposedInterface.html#API_102)。

## 验证

从 Windows 项目根目录运行以下命令。后两项需要一台已授权的 Android ARM64 设备，多台时可加 `-s 设备序列号`。

```powershell
python tools/build.py
python tools/test_android.py
python tools/test_features.py
```

| 测试入口 | 检查内容 |
| --- | --- |
| [test_android.py](../tools/test_android.py) | 在主机上运行 `tests/*Test.java`，再把 `tests/*_test.cpp` 编译为独立的 ARM64 程序，在设备临时目录运行。 |
| [test_features.py](../tools/test_features.py) | 在主机上用真实 API 类库模拟入口和拦截器调用，再使用对应版本的 `classes.jar`，在 Android 上验证配置、默认值、区服隔离、状态校验、清空和模块扩展。 |

验证内部版时给以上三条命令都加上 `--edition internal`。两组测试会额外运行 `tests/internal/` 中的原生用例和 `tests/internal/android/` 中的配置用例。

测试不会安装 APK。框架实际加载、[冷启动与按需唤起](development-notes.md#冷启动检查)、页面交互和游戏内联动需要另外验收。各专题的历史验证范围见[开发文档索引](development-notes.md#文档索引)。
