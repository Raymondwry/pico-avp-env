# 远景 Horizon

[下载 Horizon.apk · 1.0.11](https://github.com/Raymondwry/pico-avp-env/releases/download/v1.0.11/Horizon.apk)

在 PICO Space Pro 上安装这一个 APK 即可。**White Sands（白沙）和 Yosemite（优胜美地）** 随应用安装，离线可用。其余 9 个环境点击灰色预览图即可下载，下载完成后可离线使用。

## 使用

- 灰色预览图右下方的箭头表示尚未下载。下载中断后可点击重试，已校验的分块会保留。
- 下载完成后选择白天或夜间进入。Jupiter（木星）仅提供白天。
- 旋转头显旋钮实时调节沉浸度。抬腕后注视「环境」或「应用」按钮并捏合，即可打开对应面板。
- 首次使用请允许手部和眼动追踪。卸载应用或清除应用数据会删除已下载的环境。

## 升级

- 已使用按需下载版的用户可直接覆盖安装同签名新版。请勿卸载或清除应用数据。
- **Stage 65.0 内置全部环境的用户请勿直接覆盖安装。** 先在电脑上配置 adb，连接头显并预留 9 GiB。使用支持迁移的 1.0.2 或后续兼容包，在仓库根目录运行 `python3 viewer/stage/upgrade.py Horizon.apk`。页首的 1.0.0 不支持迁移。
- 工具会先校验已知的 650 构建并在头显上备份，随后覆盖安装并启动。首次启动请等待「正在迁移」结束。中断时重新启动应用即可重试。迁移成功后会释放临时备份空间。若此前已直接覆盖，工具无法从新版恢复旧包内置资源。

## 本地构建

在 `viewer/` 配置本地签名文件 `local.jks` 对应的环境变量 `HORIZON_KS_PASS`，执行 `sh build.sh` 生成 `dist/Horizon.apk`。请保留作为资源输入的 `viewer/Horizon.apk`。

构建使用本地 `Horizon.apk` 中的基础资源、`tool/ziglang`、`../sdk/`、`glslangValidator` 和 SPIRV-Tools（`spirv-dis`、`spirv-as`、`spirv-opt`、`spirv-val`）。Stage 控件通过 Gradle 8.11.1 构建，首次构建需联网获取 PICO Spatial UI 6.3.4 和 Compose 依赖。默认使用 `../sdk/gradle-8.11.1/bin/gradle` 和 `../sdk/` 下的 Android SDK（平台 35、Build Tools 35.0.0），可通过 `GRADLE` 和 `ANDROID_HOME` 指定。

安装后在 `viewer/` 执行 `python3 stage/check_scenes.py dist/Horizon.apk /tmp/horizon-check` 检查内置场景。已下载全部环境时，可加上 `--installed --verify-eyes` 检查 21 种昼夜组合，确认双眼没有空白图或完全重复的图像。逐眼检查需要 Pillow。手腕交互、旋钮和实际佩戴效果需单独测试。
