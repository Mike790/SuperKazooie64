"""Decode local Ghostship VADPCM resources into a small Lighthouse sound bank."""

from functools import lru_cache
from pathlib import Path
import struct
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parent.parent
OUTPUT_RATE = 22000  # Lighthouse's configured AI sample rate.
SAMPLES = "sound/samples/"


def read_tuning(archive):
    """Read the sample names and pitch multipliers from Ghostship's audio banks."""
    tuning = {}
    for name in archive.namelist():
        if not name.startswith("sound/banks/"):
            continue
        bank = archive.read(name)
        _, instruments = struct.unpack_from("<II", bank, 64)
        offset = 72
        for _ in range(instruments):
            valid = bank[offset]
            offset += 1
            if not valid:
                continue
            envelope_count, = struct.unpack_from("<I", bank, offset + 3)
            offset += 7 + envelope_count * 4
            flags, = struct.unpack_from("<I", bank, offset)
            offset += 4
            for bit in (1, 2, 4):
                if flags & bit:
                    length, = struct.unpack_from("<I", bank, offset)
                    offset += 4
                    path = bank[offset:offset + length].decode()
                    pitch, = struct.unpack_from("<f", bank, offset + length)
                    if bit == 2 and pitch > 0:
                        tuning.setdefault(path, pitch)
                    offset += length + 4
    return tuning


def decode_vadpcm(resource):
    _, sample_count, _, _, loop_state_count = struct.unpack_from("<5I", resource, 64)
    offset = 84 + loop_state_count * 2
    order, predictors, coefficient_count = struct.unpack_from("<3I", resource, offset)
    if order != 2 or coefficient_count != predictors * 16:
        raise ValueError("Expected a two-tap Ghostship ADPCM book")
    offset += 12
    book = struct.unpack_from(f"<{coefficient_count}h", resource, offset)
    offset += coefficient_count * 2
    size, = struct.unpack_from("<I", resource, offset)
    if size % 9 or size > len(resource) - offset - 4:
        raise ValueError("Invalid Ghostship ADPCM size")
    # The encoded bytes are followed by a length-prefixed source name.
    data = resource[offset + 4:offset + 4 + size]
    output = [0, 0]
    for frame in range(min((sample_count + 15) // 16, size // 9)):
        chunk = data[9 * frame:9 * frame + 9]
        if len(chunk) < 9:
            raise ValueError("Truncated Ghostship ADPCM frame")
        shift, predictor = chunk[0] >> 4, chunk[0] & 15
        if shift > 12 or predictor >= predictors:
            raise ValueError("Invalid Ghostship ADPCM frame header")
        coefficients = book[predictor * 16:predictor * 16 + 16]
        # Match the scalar aADPCMdecImpl in Ghostship's audio/mixer.c.
        for half in (chunk[1:5], chunk[5:9]):
            residuals = [((nibble + 8) % 16 - 8) << shift
                         for byte in half for nibble in (byte >> 4, byte & 15)]
            prior2, prior1 = output[-2:]
            for i, residual in enumerate(residuals):
                acc = coefficients[i] * prior2 + coefficients[8 + i] * prior1 + (residual << 11)
                acc += sum(coefficients[7 + i - j] * residuals[j] for j in range(i))
                output.append(max(-32768, min(32767, acc >> 11)))
    return output[2:2 + sample_count]


def resample(pcm, pitch):
    stride = 32000 * pitch / OUTPUT_RATE
    result = []
    for i in range(round(len(pcm) / stride)):
        source = i * stride
        a = min(int(source), len(pcm) - 1)
        b = min(a + 1, len(pcm) - 1)
        result.append(round(pcm[a] + (pcm[b] - pcm[a]) * (source - int(source))))
    return result


def main(archive_path=ROOT / "SuperMario64-Ghostship/sm64.o2r", out=ROOT / "playable"):
    output = out / "mario-sounds.bin"
    with ZipFile(archive_path) as archive:
        paths = {}
        for name in archive.namelist():
            if name.startswith(SAMPLES):
                bank, slot = name.removeprefix(SAMPLES).split("/")
                paths[bank, int(slot[:2], 16)] = name
        tuning = read_tuning(archive)

        @lru_cache(maxsize=None)
        def clip(bank, slot, rate_scale):
            name = paths[bank, slot]
            pcm = resample(decode_vadpcm(archive.read(name)), tuning.get(name, 1.0) * rate_scale)
            return struct.pack(f"<{len(pcm)}h", *pcm)

        # Keys are the bank and ID fields in Ghostship's sounds.h. Voice events
        # choose the named takes from the Mario and Mario/Peach sample banks.
        clips = {}
        for event, slot in {
            0: 0, 1: 1, 2: 2, 4: 4, 5: 5, 6: 6, 7: 7, 8: 8, 9: 9, 10: 10,
            11: 11, 12: 12, 13: 13, 14: 14, 15: 15, 0x11: 3, 0x22: 7, 0x24: 1,
            0x2B: 4, 0x2C: 4, 0x2D: 4, 0x2E: 0x18, 0x2F: 0x19, 0x30: 0x10,
            0x34: 0x14, 0x35: 0x15, 0x37: 0x17,
        }.items():
            clips[0x200 | event] = clip("sfx_mario", slot, 1.0)
        for event, slot in {
            3: 1, 0x10: 0, 0x13: 5, 0x14: 4, 0x15: 3, 0x16: 2, 0x18: 2,
            0x19: 2, 0x1A: 2, 0x1B: 6, 0x1C: 6, 0x1D: 6, 0x1E: 8,
            0x1F: 9, 0x20: 10, 0x23: 12,
        }.items():
            clips[0x200 | event] = clip("sfx_mario_peach", slot, 1.0)
        for event, pitch in ((0, 1.15), (8, 0.85), (0x10, 1.0), (0x20, 1.2)):
            for terrain in range(8):
                clips[event + terrain] = clip("sfx_terrain", terrain, pitch)
        for event in (0x18, 0x60):
            for terrain in range(8):
                clips[event + terrain] = clip("sfx_1", 5, 1.0)
        for event, slot, pitch in ((0x33, 2, 1.0), (0x47, 2, 1.2), (0x28, 6, 1.15),
                                   (0x29, 6, 0.85), (0x2A, 6, 1.0), (0x2B, 6, 0.75)):
            clips[event] = clip("sfx_water" if slot == 2 else "sfx_terrain", slot, pitch)

        with output.open("wb") as file:
            file.write(struct.pack("<8sI", b"SK64SN01", len(clips)))
            for key, pcm in sorted(clips.items()):
                file.write(struct.pack("<II", key, len(pcm) // 2))
                file.write(pcm)
    print(f"Packed {len(clips)} Mario sound cues at {OUTPUT_RATE} Hz")


if __name__ == "__main__":
    main()
