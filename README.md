# 远景 Horizon

[下载 Horizon Stage Lite 1.0.0](https://github.com/Raymondwry/pico-avp-env/releases/download/v1.0.0/Horizon-Stage-Lite.apk)

本次只发布 Lite。内置 White Sands 和 Yosemite，另外 9 个环境可按需下载。使用相同签名的 Stage 65.0 用户可直接覆盖安装，内部版本码已从 650 升至 651。

Stage 版使用 PICO Progressive Stage 管理沉浸度和原生旋钮，场景仍由 Vulkan 双眼渲染。入口在 `viewer/stage/`，包名 `local.pico.horizon.stage56`，可与原 OpenXR 版并存。

## Stage 本地构建

在 `viewer/` 下配置 `HORIZON_KS_PASS`（对应本地 `local.jks`），执行：

- `sh build.sh`：生成 `Horizon-Stage.apk`，含 11 个环境、21 种昼夜组合。木星仅有白天。
- `sh build.sh stage lite`：生成 `Horizon-Stage-Lite.apk`，内置白沙和优胜美地，其他环境通过应用下载。

构建使用本地 `Horizon.apk` 中的基础资源、`tool/ziglang`、`../sdk/`、`glslangValidator` 和 `spirv-val`。Stage 控件通过 Gradle 8.11.1 构建，首次构建需联网获取 PICO Spatial UI 6.3.4 和 Compose 依赖。默认使用 `../sdk/gradle-8.11.1/bin/gradle` 和 `../sdk/` 下的 Android SDK（平台 35、Build Tools 35.0.0），可通过 `GRADLE` 和 `ANDROID_HOME` 指定。完整包另需 `v35/packs/` 环境资源。两个 Stage 包使用相同包名，互相覆盖安装。打开应用后可从环境面板选景；抬腕可打开环境或应用面板，沉浸度由系统旋钮调节。

首次使用请允许手部追踪和眼动追踪。先抬起的手腕上方显示一套按钮：上方「环境」，下方「应用」。注视目标按钮并捏合即可打开对应页面，再点腕部按钮会重新打开面板，让系统重新定位。控制面板是独立系统窗口，可通过系统窗口控件移动和缩放；右上角「−」最小化、「×」关闭面板，环境继续运行。没有手部权限时仍可从启动面板选景，没有眼动权限时可用另一只手指向腕部按钮并捏合。面板里的沉浸度跟随系统旋钮，只读。

真机回归：安装对应包后，在 `viewer/` 执行 `python3 stage/check_scenes.py Horizon-Stage.apk /tmp/horizon-check`。脚本通过 ADB 切换所有内置昼夜组合，保存系统合成前的双眼正面图（上左眼、下右眼），检查截图完整性和重复。手腕点击、旋钮和实际佩戴效果需单独测试。

## 使用

- White Sands 和 Yosemite 随应用安装，离线可用。
- 灰色预览和向下箭头表示环境还未下载。点击图片或下载按钮，应用会显示下载进度。
- 下载完成后，图片恢复彩色，选择白天或夜间即可进入。没有夜景的环境只提供白天选项。
- 首次下载请保持网络连接并预留安装空间。连接中断后点重试，已校验的分块会继续使用。
- 已下载的环境保存在应用私有目录，清除应用数据或卸载会同时删除这些环境。

旧版分包用户请在确认新版本资源可用后再迁移。
