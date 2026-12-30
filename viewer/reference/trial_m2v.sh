#!/bin/sh
# Smoke test only. Layout is a synthetic interleaved buffer for the AIR inputs.
set -eu
cd "$(dirname "$0")"
ref=$PWD
export RUSTUP_HOME="$ref/m2v/.rustup" CARGO_HOME="$ref/m2v/.cargo-local"
export PATH="$CARGO_HOME/bin:$PATH"
python3 prepare_m2v.py
python3 check_air.py
lib=$(find /Library/Developer/CoreSimulator/Volumes/xrOS_22N580/Library/Developer/CoreSimulator/Profiles/Runtimes -path '*/RuntimeRoot/System/Library/PrivateFrameworks/SystemEnvironments.framework/default.metallib' -print -quit)
test -s "$lib"
cd m2v
cargo +nightly-2026-11-03 build --locked -p metal2vulkan --features cli --bin metal2vulkan
out=$(mktemp -d "$ref/trial.XXXXXX")
echo "$out"
target/debug/metal2vulkan "$lib" "$out/base.spv" --profile "$ref/pico-profile.json" --function ark_base_Vertex --fragment ark_base_Fragment --vertex-descriptor "$ref/ark-base-vertex.json" --color-format 0:BGRA8Unorm --depth-format Depth32Float --emit-meta "$out/meta.json" 2>"$out/diagnostics.log" || { cat "$out/diagnostics.log";exit 1; }
for f in "$out/base.vert.spv" "$out/base.frag.spv";do
 test -s "$f"
 spirv-val --target-env vulkan1.4 "$f"
done
