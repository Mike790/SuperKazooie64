"""Extract the default high-poly Mario skeleton and its display-list resources."""

from dataclasses import dataclass, field
from pathlib import Path
import struct
from zipfile import ZIP_DEFLATED, ZipFile

ROOT = Path(__file__).resolve().parent.parent
PREFIX = "actors/mario/"
HEADER_SIZE = 64
DISPLAY_LIST = b"TLDO"
HASH_COMMANDS = {0x20, 0x31, 0x32, 0x33, 0x42}
COMMAND_FORMATS = {
    0x00: "<Q", 0x01: "", 0x02: "<BQ", 0x03: "", 0x04: "", 0x05: "",
    0x0B: "", 0x0D: "<hh", 0x0E: "<hI", 0x12: "<Bhhh", 0x13: "<BhhhQ", 0x15: "<BQ",
    0x16: "<hhh", 0x18: "<hI", 0x1C: "<IBhhh", 0x1D: "<BI",
}


def crc64(path):
    """CRC64-ECMA with libultraship's resource lookup initialization."""
    mask = (1 << 64) - 1
    value = mask
    for char in path.encode():
        value ^= char << 56
        for _ in range(8):
            value = ((value << 1) ^ (0x42F0E1EBA9EA3693 if value >> 63 else 0)) & mask
    return value


@dataclass
class Node:
    command: int
    args: tuple
    children: list = field(default_factory=list)


def read_layout(archive, name):
    resource = archive.read(name)
    data = resource[HEADER_SIZE + 4:]
    if struct.unpack_from("<I", resource, HEADER_SIZE)[0] != len(data):
        raise ValueError(f"Unexpected geometry layout size for {name}")
    parents = [[]]
    offset = 0
    while offset < len(data):
        command = data[offset]
        offset += 1
        if command == 0x10:
            fmt = ("<Bhhhhhh", "<Bhhh", "<Bhhh", "<Bh")[(data[offset] & 0x70) >> 4]
        else:
            fmt = COMMAND_FORMATS[command]
        if command in (0x10, 0x12, 0x1D) and data[offset] & 0x80:
            fmt += "Q"
        args = struct.unpack_from(fmt, data, offset)
        offset += struct.calcsize(fmt)
        if command == 0x04:
            parents.append(parents[-1][-1].children)
        elif command == 0x05:
            parents.pop()
        elif command not in (0x01, 0x03):
            parents[-1].append(Node(command, args))
    if len(parents) != 1:
        raise ValueError(f"Unbalanced geometry layout {name}")
    return parents[0]


def walk_layout(archive, paths, nodes, joints, draws, parent=-1):
    for node in nodes:
        if node.command in (0x00, 0x02):
            layout = read_layout(archive, paths[node.args[-1]])
            walk_layout(archive, paths, layout, joints, draws, parent)
        elif node.command == 0x13:
            layer, x, y, z, display_list = node.args
            index = len(joints)
            joints.append((x, y, z, parent))
            if display_list:
                draws.append((index, layer, display_list))
            walk_layout(archive, paths, node.children, joints, draws, index)
        elif node.command == 0x15:
            layer, display_list = node.args
            if display_list:
                draws.append((parent, layer, display_list))
        elif node.command == 0x0E:
            # Default cap, face, and hand branches for ordinary Mario.
            walk_layout(archive, paths, node.children[:1], joints, draws, parent)
        else:
            walk_layout(archive, paths, node.children, joints, draws, parent)


def copy_display_resources(source, target, paths, required):
    copied = set()
    while required:
        key = required.pop()
        if key in copied:
            continue
        name = paths[key]
        data = source.read(name)
        if data[4:8] == DISPLAY_LIST:
            words = iter(struct.iter_unpack("<II", data[HEADER_SIZE + 8:]))
            for w0, _ in words:
                opcode = w0 >> 24
                if opcode in HASH_COMMANDS:
                    hi, lo = next(words)
                    if opcode != 0x33:  # Debug marker refers to its own display list.
                        required.add(hi << 32 | lo)
        target.writestr(name, data)
        copied.add(key)
    return len(copied)


def main(archive=ROOT / "SuperMario64-Ghostship/sm64.o2r", out=ROOT / "playable"):
    out.mkdir(exist_ok=True)
    with ZipFile(archive) as source:
        paths = {crc64(name): name for name in source.namelist() if name.startswith(PREFIX)}
        joints, draws = [], []
        nodes = read_layout(source, PREFIX + "geo/mario_geo_load_body")
        walk_layout(source, paths, nodes, joints, draws)
        draws = [draw for draw in draws if draw[1] == 1]  # Opaque body without wing-cap effects.
        if len(joints) != 20 or not draws:
            raise ValueError(f"Unexpected Mario skeleton with {len(joints)} joints")
        with (out / "mario-model.bin").open("wb") as model:
            model.write(struct.pack("<8sII", b"SK64MD01", len(joints), len(draws)))
            for joint in joints:
                model.write(struct.pack("<hhhh", *joint))
            for draw in draws:
                model.write(struct.pack("<hHQ", *draw))
        with ZipFile(out / "sk64-mario.o2r", "w", ZIP_DEFLATED) as resources:
            count = copy_display_resources(source, resources, paths, {draw[2] for draw in draws})
        print(f"Packed {len(joints)} Mario joints, {len(draws)} draw nodes and {count} resources")


if __name__ == "__main__":
    main()
