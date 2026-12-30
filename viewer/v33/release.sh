set -eu
sh v32/ui.sh
sh v32/native.sh
sh v32/patch.sh
sh v33/deploy.sh assets/vk/graphs/*/*/graph.*.spv assets/vk/Ibis/draws.bin assets/vk/Jellyfish/draws.bin classes.dex lib/arm64-v8a/libhorizon.so
