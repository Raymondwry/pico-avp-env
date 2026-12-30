set -e
export JAVA_HOME=$PWD/../sdk/amazon-corretto-17.jdk/Contents/Home
zig=$PWD/tool/ziglang/zig
"$zig" cc -target aarch64-linux-musl -fPIC -O2 -fno-builtin -Iinc/vulkan -I. -I$JAVA_HOME/include -I$JAVA_HOME/include/darwin -Ixr/prefab/modules/headers/include -c vk26/qa/xr.c -o vk26/qa/xr.o
"$zig" cc -target aarch64-linux-musl -fPIC -O2 -fno-builtin -Iinc/vulkan -I. -I$JAVA_HOME/include -I$JAVA_HOME/include/darwin -c valley/original.c -o vk26/qa/vk_rt.o
