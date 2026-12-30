set -eu
sh v32/ui.sh
sh v32/native.sh
sh v32/patch.sh
sh v32/deploy.sh assets/vk/graphs/Ibis/ShaderGraph_[2345]/graph.*.spv assets/vk/Yak/draws.bin classes.dex lib/arm64-v8a/libhorizon.so
