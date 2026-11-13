"""Stage the user's Banjo archive and migrate legacy soundfonts with pinned Torch."""

from hashlib import sha1
from pathlib import Path
import shutil
import struct
import subprocess
from tempfile import TemporaryDirectory
from zipfile import ZIP_DEFLATED, ZipFile

ROOT = Path(__file__).resolve().parent.parent
LEGACY_VERSION = struct.pack(">HHH", 1, 1, 0)
HOST_VERSION = struct.pack(">HHH", 1, 2, 2)
REQUIRED_BANKS = {"assets/sfx_bank", "assets/instrument_bank"}
SOUNDFONT = ROOT / "Lighthouse-1.2.2/assets/yaml/us/rev0/soundfont.yaml"
TORCH = ROOT / ".build/lighthouse/TorchExternal/src/TorchExternal-build/torch.exe"


def build_audio_archive(source, workdir, torch, soundfont_path):
    # Torch takes an N64-format buffer. Populate only the header and the two
    # banks already present as raw blobs in Lighthouse's legacy archive.
    buffer = bytearray(64)
    buffer[:4] = bytes.fromhex("80371240")
    soundfont = soundfont_path.read_text()
    banks = ((0xD846C0, 0xD954B0, 0x10DF0), (0xEA3EB0, 0xEADE60, 0x9FB0))
    for index, (old_ctl, old_tbl, old_size) in enumerate(banks, 1):
        for kind, old_offset in (("ctl", old_ctl), ("tbl", old_tbl)):
            data = source.read(f"soundfont/soundfont{index}{kind}")
            if len(data) < 68 or data[4:8] != b"BLBO":
                raise ValueError(f"Invalid legacy soundfont {index} {kind}")
            size, = struct.unpack_from("<I", data, 64)
            if size != len(data) - 68:
                raise ValueError(f"Invalid soundfont {index} {kind} size")
            offset_key = "tbl_offset" if kind == "tbl" else "offset"
            soundfont = soundfont.replace(f"  {offset_key}: 0x{old_offset:X}\n",
                                          f"  {offset_key}: 0x{len(buffer):X}\n")
            if kind == "ctl":
                soundfont = soundfont.replace(f"  size: 0x{old_size:X}\n", f"  size: 0x{size:X}\n")
            buffer.extend(data[68:])

    input_path = workdir / "audio-data.z64"
    input_path.write_bytes(buffer)
    (workdir / "audio").mkdir()
    (workdir / "audio/soundfont.yaml").write_text(soundfont)
    (workdir / "config.yml").write_text(f"""{sha1(buffer).hexdigest()}:
  name: Banjo-Kazooie legacy soundfonts
  path: audio
  config:
    gbi: F3DEX_BK64
    sort: OFFSET
    output:
      binary: migrated-audio.o2r
""")
    subprocess.run([torch, "o2r", input_path, "-s", workdir, "-d", workdir, "-S", "soundfont.yaml"],
                   cwd=workdir, check=True)
    return workdir / "migrated-audio.o2r"


def main(installed=ROOT / "BanjoKazooie-Lighthouse/bk.o2r", staged=ROOT / "playable/bk.o2r",
         torch=TORCH, soundfont=SOUNDFONT):
    if not installed.exists() and staged.exists():
        with ZipFile(staged) as source:
            if source.read("portVersion")[:4] == HOST_VERSION[:4] and REQUIRED_BANKS <= set(source.namelist()):
                print("Reusing the converted local Banjo archive")
                return
    with ZipFile(installed) as source:
        version = source.read("portVersion")
        if version[:4] == HOST_VERSION[:4] and REQUIRED_BANKS <= set(source.namelist()):
            if installed.resolve() != staged.resolve():
                shutil.copyfile(installed, staged)
            return
        if version != LEGACY_VERSION:
            raise ValueError("Expected a Lighthouse 1.2 archive or a legacy 1.1.0 archive with raw soundfonts")

        with TemporaryDirectory(dir=staged.parent, prefix="bk-audio-") as directory:
            workdir = Path(directory)
            converted = workdir / "bk.o2r"
            with ZipFile(build_audio_archive(source, workdir, torch, soundfont)) as audio:
                if not REQUIRED_BANKS <= set(audio.namelist()):
                    raise ValueError("Torch output is missing the converted soundfont banks")
                with ZipFile(converted, "w", ZIP_DEFLATED) as target:
                    for name in source.namelist():
                        data = HOST_VERSION if name in {"portVersion", "assets/portVersion"} else source.read(name)
                        target.writestr(name, data)
                    original_names = set(source.namelist())
                    for name in audio.namelist():
                        if name.startswith("assets/") and name not in original_names:
                            target.writestr(name, audio.read(name))
            converted.replace(staged)


if __name__ == "__main__":
    main()
