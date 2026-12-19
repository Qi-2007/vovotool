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
| 合成、日委、派遣 | Crafting、DailyClaim、Expedition | crafting、daily_claim、handbook_daily、expedition |
| 自动拾取、区域操作 | AutoPickup、RegionUnlock | auto_pickup、region_unlock |
| UID、队伍读条、传送 | UidVisibility、TeamLoading、TeleportAnimation | uid_visibility、team_loading、teleport_animation |
| 角色虚化、切换 | AvatarFade、AvatarSwitch | avatar_fade、avatar_switch |
| 视场角、事件镜头、雾 | Fov、EventCamera、Fog | fov、event_camera、fog |
| 图形总设置、分辨率、帧率、特效、植被 | Graphics、Resolution、FrameRate、Effects、Vegetation | graphics、resolution、frame_rate、effects、vegetation、vulkan_renderer |
| 图像读回、渲染诊断 | Photo、RenderProbe | photo、render_probe |
| 国服扫码登录、系统帧率策略 | QrLogin、SystemFps | 纯 Java，分别使用 QrLoginBridge 和 SystemFpsUnlock |

多个图形控件由 `GraphicsSettings` 统一校验并一次保存。键盘处理器绑定到当前 Activity，其余功能由
[FeatureRegistry](../app/src/main/java/com/qi/vovotool/features/FeatureRegistry.java) 创建。注册顺序决定同一分类内的控件顺序。

## 添加公开功能

1. 参考 [FogFeature](../app/src/main/java/com/qi/vovotool/features/FogFeature.java)，在同一目录写一个 `Feature` 子类，在注册表构造函数中注册。简单的本地设置只需实现 `build`。带快捷键的操作可以继承 `ShortcutFeature`。
2. 需要跨进程设置时，在 `write` 中使用传入的 `config.prefs`，通过 `config.put` 同时写入键和值。按需沿用 `Settings.effective` 的功能等级判断。游戏启动和后续轮询都会调用 `apply`。保留 `FeatureConfig.LEGACY` 的 43 个旧列名和顺序，新键会自动追加。
3. 需要回传整数数组时，声明静态 `FeatureState`，设置唯一名称、长度、采集函数，并通过构造函数传给 `super`。界面在 `refresh` 读取已校验的值。切换区服会清空状态和一次性请求。只允许本机发起的命令在 `localCall` 处理，未识别时返回 `null`。调用者检查、区服选择和系统帧率专用通道由 `ConfigProvider` 负责。
4. 需要原生实现时，在 [features.hpp](../app/src/main/cpp/features.hpp) 引入对应头文件，按需接入初始化或更新函数。现有 JNI 声明保留在 `NativeBridge.java`，实现按功能拆到 `jni/` 并由 `jni/exports.hpp` 引入。新增 JNI 也可以在功能类内声明，导出名须与声明类匹配。

界面、配置提供者、启动配置和运行中的控制器各有独立的注册表实例。避免在静态变量里保存 Activity、控件或某个区服的偏好对象。构造函数不应调用 JNI，设置进程也会创建功能对象。

## 构建版本

`python tools/build.py` 默认构建公开版，等价于 `python tools/build.py --edition public`。Linux 脚本 `tools/build_linux.py` 支持相同选项。公开版编译 `app/src/main/java` 和所选 Xposed 入口目录，构建脚本在构建目录生成空的 `EditionFeatures.register`。

在独立的内部仓库中增加以下入口，再运行 `python tools/build.py --edition internal`。内部编译中间文件放在 `build/internal/`，APK 文件名带 `-internal`。两个版本沿用相同包名，无法在同一用户下并排安装。

| 内部仓库相对路径 | 入口约定 |
| --- | --- |
| `app/src/internal/java/com/qi/vovotool/InternalFeatures.java` | 同包的 `static void register(FeatureRegistry registry)`，调用 `registry.register(...)` |
| `app/src/internal/cpp/internal.hpp` | 在现有匿名命名空间内引入，定义 `internal::install(P)` 和 `internal::update(P)`，无原生操作时可为空函数 |
| `app/src/internal/cpp/internal_jni.hpp` | 在全局作用域引入，仅放扩展导出，无 JNI 时可为空文件 |

三份入口缺一会停止内部构建。公开构建不会读取以上源码。不要手动编辑生成的 Java 注册入口。

## Xposed 接口选择

`--xposed-api` 和 `--edition` 独立选择。同一个 APK 只包含一个入口。两种接口的依赖都只用于编译，运行时由框架提供。

| 构建选项 | 模块入口与要求 | 产物 |
| --- | --- | --- |
| `modern`（默认） | [libxposed 102.0.0](https://central.sonatype.com/artifact/io.github.libxposed/api/102.0.0)，目标 API 102，使用 API 101 起提供的回调 | `build/`，文件名以 `-arm64.apk` 结束 |
| `legacy` | XposedBridge API 82 编译库，沿用原清单的 `xposedminversion=93` | `build/legacy/`，文件名以 `-arm64-legacy.apk` 结束 |

表中为 Windows 公开版路径。内部版在对应构建目录下增加 `internal/`，Linux 包在扩展名前增加 `-linuxbuild`。已有 Windows 工具链时，按需要选用以下命令。

```powershell
python tools/setup_toolchain.py --xposed-only
python tools/build.py

python tools/setup_toolchain.py --xposed-only --xposed-api legacy
python tools/build.py --xposed-api legacy
```

[现代版元数据](../app/src/modern/resources/META-INF/xposed/)维护 Java 入口、原生库名、作用域和模块版本要求。兼容版从同一份列表生成旧格式的 assets 和 Manifest 元数据。原生入口仍是 `libgipc.so` 中的 `native_init`。模块保留进程级原生状态，未启用热重载。

现代入口在 `onModuleLoaded` 记录进程名，在 `onPackageReady` 取得类加载器。两种构建通过 [HookBridge](../app/src/main/java/com/qi/vovotool/HookBridge.java) 共用回调语义。业务类和设置进程不要直接引用任一框架的类。参阅[官方迁移说明](https://github.com/LSPosed/LSPosed/wiki/Develop-Xposed-Modules-Using-Modern-Xposed-API)和 [API 102 兼容性变更](https://libxposed.github.io/api/io/github/libxposed/api/XposedInterface.html#API_102)。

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
| [test_features.py](../tools/test_features.py) | 使用 `tools/build.py` 构建公开版时生成的 `build/classes.jar`，在 Android 上验证配置列顺序、默认值、区服隔离、状态校验、清空和模块扩展。 |

现代版的 `test_features.py` 还会在主机上用真实 API 类库模拟入口和拦截器调用。验证兼容包时使用 `python tools/test_features.py --xposed-api legacy`。测试不会安装 APK。框架实际加载、页面交互和游戏内联动需要另外验收。各专题的历史验证范围见[开发文档索引](development-notes.md#文档索引)。
