set -eu
# Stage replacement meshes under distinct names to avoid masking by installed splits.
mkdir -p v32/stage/assets/patch/Starfish/mesh v32/stage/assets/vk/Starfish
cp assets/scene/Starfish/mesh/*.bin v32/stage/assets/patch/Starfish/mesh/
python3 - <<'PY'
from pathlib import Path
p=Path('assets/vk/Starfish/draws.bin')
data=p.read_bytes()
assert b'scene/Starfish/mesh/' in data
(Path('v32/stage')/p).write_bytes(data.replace(b'scene/Starfish/mesh/',b'patch/Starfish/mesh/'))
PY
