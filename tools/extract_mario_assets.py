"""Package animation resources from the user's existing archive."""
from pathlib import Path
import zipfile
import struct
root = Path(__file__).resolve().parent.parent


def main(source=root / 'SuperMario64-Ghostship/sm64.o2r', out=root / 'playable'):
    out.mkdir(exist_ok=True)
    with zipfile.ZipFile(source) as archive:
        animations = {}
        for name in archive.namelist():
            if name.startswith('assets/anims/anim_'):
                index = int(name.rsplit('_', 1)[-1], 16)
                data = archive.read(name)
                if data[4:8] != b'MINA':
                    raise ValueError(f'Invalid animation resource {name}')
                animations[index] = data[64:]
        if set(animations) != set(range(209)):
            raise ValueError('Expected all 209 SM64 US animations')
        with (out / 'mario-animations.bin').open('wb') as f:
            f.write(b'SK64AN01' + struct.pack('<I', len(animations)))
            for index, data in sorted(animations.items()):
                f.write(struct.pack('<II', index, len(data)))
                f.write(data)
    print(f'Packed {len(animations)} original Mario animations into {out}')


if __name__ == '__main__':
    main()
