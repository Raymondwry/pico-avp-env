set -e
export JAVA_HOME=$PWD/../sdk/amazon-corretto-17.jdk/Contents/Home
zig=$PWD/tool/ziglang/zig
"$zig" cc -target aarch64-linux-musl -fPIC -O2 -fno-builtin -Iinc/vulkan -I. -I$JAVA_HOME/include -I$JAVA_HOME/include/darwin -Ixr/prefab/modules/headers/include -c v34/pose.c -o xr.o
"$zig" cc -target aarch64-linux-musl -fPIC -O2 -fno-builtin -Iinc/vulkan -I. -I$JAVA_HOME/include -I$JAVA_HOME/include/darwin -c vk_rt.c -o vk_rt.o
