"""Prepare a Windows release using local game archives."""

import argparse
from pathlib import Path
from tempfile import TemporaryDirectory
from zipfile import BadZipFile

import extract_mario_assets
import extract_mario_audio
import extract_mario_model
import stage_banjo_archive

MARIO_FILES = ("mario-animations.bin", "mario-model.bin", "mario-sounds.bin", "sk64-mario.o2r")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("game_dir", type=Path)
    inputs = parser.add_mutually_exclusive_group(required=True)
    inputs.add_argument("--mario-archive", type=Path)
    inputs.add_argument("--banjo-archive", type=Path)
    args = parser.parse_args()
    game_dir = args.game_dir.resolve()

    try:
        if args.banjo_archive:
            stage_banjo_archive.main(
                args.banjo_archive.resolve(), game_dir / "bk.o2r",
                game_dir / "setup/torch.exe", game_dir / "assets/yaml/us/rev0/soundfont.yaml",
            )
            return

        with TemporaryDirectory(dir=game_dir, prefix="mario-setup-") as temporary:
            out = Path(temporary)
            extract_mario_assets.main(args.mario_archive, out)
            extract_mario_model.main(args.mario_archive, out)
            extract_mario_audio.main(args.mario_archive, out)
            for name in MARIO_FILES:
                (out / name).replace(game_dir / name)
    except (BadZipFile, OSError, ValueError, KeyError) as error:
        parser.exit(1, f"Could not prepare game data: {error}\n")


if __name__ == "__main__":
    main()
