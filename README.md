# 远景 Horizon

PICO 头显上的 Vulkan 环境查看器。首页可选择环境和已安装应用，注视「环境」「应用」按钮时会抬起，悬停高亮沿圆角裁切。

## APK Release

当前版本：`0.31`

- Release 页面：[v0.31](https://github.com/Raymondwry/pico-avp-env/releases/tag/v0.31)
- 基础包：[Horizon-HDR.apk](https://github.com/Raymondwry/pico-avp-env/releases/download/v0.31/Horizon-HDR.apk)

头显已安装场景分发包时，只更新基础包：

```sh
adb install-multiple -r Horizon-HDR.apk
```

完整安装需要同时装上各场景分发包。基础包本身不包含环境贴图和场景网格。

本地打包产物位于 `viewer/v35/Horizon-HDR.apk`。
