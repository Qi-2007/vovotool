# 界面与角色回归

开启[运行状态上报](development-notes.md#后台通信与诊断)后可查看下表的诊断字段。排查时需记录区服、模块版本、功能等级和对应开关，再比较同一游戏进程里开关前后的画面。功能默认值只在当前等级允许时生效。

| 功能 | 配置键 | 默认值 | 诊断字段 |
| --- | --- | --- | --- |
| 隐藏 UID | `hide_uid` | 开 | `uidState` |
| 反角色虚化 | `disable_character_fade` | 开 | `avatarFadeState` |
| 隐藏伤害跳字 | `hide_damage_text` | 关 | `damageTextState` |
| 禁用水下遮罩 | `disable_underwater_mask` | 关 | `underwaterMaskState` |
| 禁用镜头碰撞处理 | `disable_camera_collision` | 关 | `cameraCollisionState` |
| 禁用攀爬镜头回正 | `disable_climb_recenter` | 关 | `climbRecenterState` |
| 快速调整时间 | `clock_speedup` | 关 | `clockSpeedupState` |
| 取消队伍读条 | `skip_team_loading` | 开 | `teamLoadingState` |

以上功能都可以独立于 PC 界面开关生效。对照时应同时覆盖主开关开启和关闭两种情况。历史记录中提到的旧版开关联动、临时安装状态或旧版数值不适用于所有版本。

## UID 和派蒙菜单

回归要看两个位置。右下角 HUD 需要隐藏并能恢复文字。派蒙菜单还要让标签、外框和复制按钮随 UID 一起消失或恢复。关闭功能后重新打开菜单，确认文字仍完整。`uidState` 的五项依次为状态、请求开关、已应用标记、发现次数和写入次数。

0.1.5 最初只覆盖 HUD。0.1.9 至 0.1.10 增加菜单与外框，0.1.11 改为只控制菜单父节点，保留游戏原始文字。同一进程内已经验证隐藏、恢复、重新隐藏及重新打开菜单。7.3 的维护者回归还验证了关闭 PC 主开关后 HUD 仍保持隐藏。

## 角色虚化

使用相同角色和相同近距离构图做开启、关闭、重新开启三次对照。检查普通淡出仍然有效、切换镜头后不会继续修改旧对象。仅观察到组件被识别，还不能证明近距离的画面正常。

2026-11-16 的近镜头样本中，游戏的镜头因子保持约 0.510892，最终可见度依次为 1、0.510892、1。后来的 7.3 维护者复测只核对了两个组件和恢复计数。剧情、拍照及所有特殊角色状态尚未逐一覆盖。见[角色虚化测试](../tests/avatar_fade_test.cpp)。

## 隐藏伤害跳字

参考 [Fufu 的伤害显示开关](https://github.com/FufuLauncher/FufuLauncher.UnlockerIsland/blob/4955579d4a9e5211b694966e69f0dfd9bba8ed0c/FufuLauncher.UnlockerIsland/HideUI/HideUI.cpp#L278-L284)，只控制 `MonoParticleDamageTextContainer.ShowOneDamageText`。7.3 国服入口为 `0xab9dcd0`，国际服为 `0xa7a4aa0`。两服分别校验函数入口和读取栈参数的指令。普通伤害和自定义伤害数字共用这个入口，治疗、元素反应文字和计分各有独立入口。

在「管理 → 画面」依次关闭、开启、关闭该选项，分别观察下一次普通伤害、暴击和自身受伤时的数字。检查治疗数字与元素反应文字始终可见。切换区服后核对开关各自保存。`damageTextState` 的两项分别是安装状态和开关值。状态 0 表示等待加载，1 表示已就绪，−1 表示指纹不匹配，−2 表示安装失败。

[原生测试](../tests/damage_text_test.cpp)覆盖开关和参数转发，[指纹测试](../tests/feature_pins_test.cpp)覆盖两服校验和失败隔离。用户反馈 0.1.44 隐藏伤害跳字功能测试正常，未注明测试区服。

## 禁用水下遮罩

参考 [Fufu 的水下遮罩实现](https://github.com/FufuLauncher/FufuLauncher.UnlockerIsland/blob/4955579d4a9e5211b694966e69f0dfd9bba8ed0c/FufuLauncher.UnlockerIsland/UnderwaterMask/UnderwaterMask.cpp)，在两服 7.3 的角色特效组件中定位到游泳与潜水共用的 `CLOSE_UNDER_WATER_MOSAIC` 标志。只在 `OJHDOPENONI.LateTick` 执行期间临时置位，让游戏自行移除已有遮罩并继续处理其他特效。游戏在对话期间已经置位时保留原值。

| 区服 | LateTick RVA | 遮罩标志 RVA（单字节） |
| --- | --- | --- |
| 国服 | `0x86eb810` | `0x15ce3720` |
| 国际服 | `0x8da3b3c` | `0x15d19d80` |

[原生测试](../tests/underwater_mask_test.cpp)核对两处读指令的目标地址、热切换、嵌套调用和异常恢复。`underwaterMaskState` 的两项分别是安装状态和开关值，状态码与伤害跳字一致。实机回归时，分别在水面游泳和潜水时开启、关闭开关，检查遮罩消失和恢复、水花保留、出水后再次入水的表现。

用户反馈 0.1.45 的「禁用水下遮罩」功能测试正常，未注明测试区服。

## 禁用镜头碰撞处理

参考 [Fufu 的镜头碰撞实现](https://github.com/FufuLauncher/FufuLauncher.UnlockerIsland/blob/4955579d4a9e5211b694966e69f0dfd9bba8ed0c/FufuLauncher.UnlockerIsland/CameraCollision/CameraCollision.cpp)。开关在「管理 → 画面」，默认关闭。只在主界面的普通跟随和攀爬镜头下生效。地图、祈愿、拍照、非攀爬时的平行镜头和过场保留原有处理。角色移动与场景碰撞规则保持不变。

7.3 的 `FCPGFOAPCLG.IJCCDKDAHBA` 入口为国服 `0x88b2e2c`、国际服 `0x8f670b0`。校验入口、碰撞判断、`LookAt` 读取和事件目标判断。传入的 `JPIPEBDMJPD` 是未装箱的引用参数。仅当模式（+0x240）为 Normal 或攀爬时的 Parallel、跳过标志（+0x291）为 0 且事件目标标志（+0x293）为有效布尔值时，在原函数执行期间临时将跳过标志设为 1。`cameraCollisionState` 依次记录安装状态与开关值。

0.2.3 在魅族 20 Pro 国服 7.3 实测，起攀时主界面动作面板先由普通状态变为 Climb（2），随后镜头从 Normal（0）切换为 Parallel（1）。旧版只处理 Normal。新版逐次读取 `MonoInLevelMainPage.currentActionPanelState`（+0x2c8），仅在攀爬时将 Parallel 纳入处理。两服独立校验动作状态的读写位置，校验失败时仍保留普通跟随镜头的适配。

[原生测试](../tests/camera_collision_test.cpp)覆盖两服页面识别、攀爬和落地、镜头模式、参数转发、开关和异常恢复。实机回归时让角色背靠墙，保持镜头距离并转动视角，对照开关前后镜头是否自动拉近。再检查进入地图、祈愿和拍照页面后返回的表现。

用户反馈 0.1.46 的「禁用镜头碰撞处理」功能测试正常，未注明测试区服。

## 禁用攀爬镜头回正

0.2.4 在「管理 → 画面」增加独立开关，默认关闭，按区服保存。7.3 的 `FollowRotateParallel` 更新入口为国服 `0xeab2f44`、国际服 `0xd99a37c`。校验动作面板和旋转逻辑后，仅当主界面动作面板为 Climb、跟随镜头为 Parallel 时，在更新期间临时设置手动旋转标志。游戏继续处理转向输入和俯仰限制。原函数返回后恢复标志，开关不依赖镜头碰撞或 PC 键鼠设置。

魅族 20 Pro 国服 7.3 上同时开启两个开关，起攀时记录到跟随镜头更新后的自动旋转标志为 0。用户反馈 0.2.4 攀爬镜头实机测试正常。国际服完成静态校验和隔离测试。

[原生测试](../tests/climb_recenter_test.cpp)检查两服、独立开关、手动转向输入、主界面限制和异常退出。实机回归时从斜侧视角松开镜头控制后起攀，检查能否保持方向，再手动转向、落地。关闭开关再起攀，确认恢复游戏行为。

## 快速调整时间

参考 [Fufu 的时钟页面实现](https://github.com/FufuLauncher/FufuLauncher.UnlockerIsland/blob/4955579d4a9e5211b694966e69f0dfd9bba8ed0c/FufuLauncher.UnlockerIsland/Core/Hooks.cpp#L177-L230)。在高级功能等级的「管理 → 其他功能」中开启。游戏窗口有焦点且派蒙时钟已进入调时动画时生效。确认、选择目标时刻、结束动画和恢复镜头都由游戏处理，模块不会强制关闭时钟页。

7.3 两服的 `LevelTimeManager.TargetTick` 入口分别是国服 `0xcbc10c0` 和国际服 `0xcc3a56c`。核对 Clock 状态和完成回调所指向的页面，兼容直接回调和两种捕获页面的镜头回调。页面已加载、正在调时且未关闭时，在原调用期间将动画进度 `_targetTickTime` 推进到 `_targetInternalHour`。保留游戏自己的完成分支和状态复位。`clockSpeedupState` 依次记录安装状态、有效开关和加速完成次数。

[隔离测试](../tests/clock_speedup_test.cpp)覆盖两服页面状态、回调归属、跨日、失焦和异常恢复。实机回归时分别比较同日与跨日调时，确认时钟可再次操作、镜头恢复正常。取消选择、剧情调时和禁止调时场景应保持原行为。

用户反馈 0.1.47 的「快速调整时间」功能测试正常，未注明测试区服。

## 队伍配置

分别检查键盘和派蒙菜单入口。保留原有页面过渡及未就绪时的等待，退出页面后检查下一次进入是否仍然正常。`teamLoadingState` 依次记录安装状态、开关、调用次数、跳过次数、等待次数、最近时长及已用时间，最后两项的单位为毫秒。

0.1.28 的实机对照中，关闭时保留了约 2 秒读条。开启后从菜单进入仍等待约 0.517 秒完成收起过渡，随后进入队伍页。该次没有修改队伍或保存角色选择。见[队伍页面测试](../tests/team_loading_test.cpp)。
