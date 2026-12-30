# Horizon 0.11 · PICO Space Pro

每项均为独立冷启动。通过要求为加载指定地图、GL 返回 0、帧缓冲完整、提交双眼首帧，并核对运行时 ADR 组数。

|环境|入口|ADR 组数|网格分段|首帧|
|---|---|---:|---:|---|
|Cinema|Day|0|2|通过|
|Cinema|Night|0|2|通过|
|Jupiter|Sky|0|128|通过|
|Bora Bora|Sky|0|346|通过|
|Bora Bora|Night|5|346|通过|
|Haleakalā|Sky|0|116|通过|
|Haleakalā|Night|8|116|通过|
|Joshua Tree|Sky|0|238|通过|
|Joshua Tree|Night|12|238|通过|
|Lake Vrangla|Sky|0|147|通过|
|Lake Vrangla|Night|5|147|通过|
|Mount Hood|Sky|0|123|通过|
|Mount Hood|Night|7|123|通过|
|The Moon|Sky|0|108|通过|
|The Moon|Night|9|108|通过|
|White Sands|Sky|0|50|通过|
|White Sands|Night|13|50|通过|
|Yosemite|Sky|0|204|通过|
|Yosemite|Night|7|204|通过|
|Thórsmörk|Sky|0|33|通过|
|Thórsmörk|Night|11|33|通过|

## 还原范围

冰岛的 ShaderGraph 中有 13 张识别出启用的夜景乘加分支。当前网格引用其中的 11 组昼夜纹理。其余 66 组使用旧版材质的 EnableADRSupport 和对应 scale、bias 参数，沿用同一乘加公式。旧版公式为推断。

曝光取各场景不透明地面纹理低分辨率 mip 的亮度中位数，目标线性亮度 0.012，增益范围 1 到 128。该值是显示适配估算。ADR 表面跳过原先额外的模拟定向光和反射。木星的两组地形通过原包绑定光照和法线。

本次未完整转换水面、天空、极光、植被动画或木星的计算图。首帧自检不衡量持续帧率、镜片清晰度、透视旋钮、系统 Dock 或与 visionOS 的视觉差异。
