"""Package animation resources from the user's existing archive. No ROM download."""
from pathlib import Path
import zipfile
import struct
root = Path(__file__).resolve().parent.parent
out = root / 'playable'
out.mkdir(exist_ok=True)
with zipfile.ZipFile(root / 'SuperMario64-Ghostship/sm64.o2r') as archive:
    animations = {}
    for name in archive.namelist():
        if name.startswith('assets/anims/anim_'):
            index = int(name.rsplit('_', 1)[-1], 16)
            data = archive.read(name)
            assert data[4:8] == b'MINA', (name, data[:16])
            animations[index] = data[64:]
    assert len(animations) >= 209
    with (out / 'mario-animations.bin').open('wb') as f:
        f.write(b'SK64AN01' + struct.pack('<I', len(animations)))
        for index, data in sorted(animations.items()):
            f.write(struct.pack('<II', index, len(data)))
            f.write(data)
print(f'Packed {len(animations)} original Mario animations into {out}')
