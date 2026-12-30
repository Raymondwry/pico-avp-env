set -eu
python3 sky_exposure.py
sh v32/native.sh
sh v34/deploy.sh assets/vk/*/night/*.frag.spv lib/arm64-v8a/libhorizon.so
