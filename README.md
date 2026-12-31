# 远景 Horizon

[下载 Horizon.apk · 1.0.0](https://github.com/Raymondwry/pico-avp-env/releases/download/v1.0.0/Horizon.apk)

在 PICO Space Pro 上安装这一个 APK 即可。**White Sands（白沙）和 Yosemite（优胜美地）** 随应用安装，离线可用。其余 9 个环境点击灰色预览图即可下载，下载完成后可离线使用。

## 使用

- 灰色预览图右下方的箭头表示尚未下载。下载中断后可点击重试，已校验的分块会保留。
- 下载完成后选择白天或夜间进入。Jupiter（木星）仅提供白天。
- 旋转头显旋钮实时调节沉浸度。抬腕后注视「环境」或「应用」按钮并捏合，即可打开对应面板。
- 首次使用请允许手部和眼动追踪。卸载应用或清除应用数据会删除已下载的环境。

## 升级

使用同一签名的 Stage 65.0 用户可以覆盖安装。新版内部版本码为 651，包名为 `local.pico.horizon.stage56`，可与早期 OpenXR 版并存。

## 本地构建

在 `viewer/` 配置本地签名文件 `local.jks` 对应的环境变量 `HORIZON_KS_PASS`，执行 `sh build.sh` 生成 `dist/Horizon.apk`。请保留作为资源输入的 `viewer/Horizon.apk`。

构建使用本地 `Horizon.apk` 中的基础资源、`tool/ziglang`、`../sdk/`、`glslangValidator` 和 `spirv-val`。Stage 控件通过 Gradle 8.11.1 构建，首次构建需联网获取 PICO Spatial UI 6.3.4 和 Compose 依赖。默认使用 `../sdk/gradle-8.11.1/bin/gradle` 和 `../sdk/` 下的 Android SDK（平台 35、Build Tools 35.0.0），可通过 `GRADLE` 和 `ANDROID_HOME` 指定。

安装后在 `viewer/` 执行 `python3 stage/check_scenes.py dist/Horizon.apk /tmp/horizon-check` 检查内置场景。手腕交互、旋钮和实际佩戴效果需单独测试。
