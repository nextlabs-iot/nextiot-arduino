"""Compile and run the Arduino library's real protocol checks without a board.

    python run_native_tests.py [--compiler g++|clang++|zig] [--no-sanitizers]

The library's pure parts (its own JSON, Ed25519 and SHA-512, the UNO R4's
SHA-256, MQTT packets, the OTA manifest and receipt rules, the ESP-NOW radio
codec) are built for the computer this runs on, against a small stand-in for
Arduino's String (shim/), and run with the sanitizers on.

The library is ../arduino in the NextLabs repository and ../.. in its own one
(these tests are its extras/tests).
"""
from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
LIBRARY = HERE.parent / "arduino" if (HERE.parent / "arduino" / "NextIoT.h").is_file() else HERE.parents[1]

SUITES = [
    ("json", ["json_test.cpp"], ["NextIoTJson.cpp"]),
    ("protocol", ["protocol_test.cpp"], ["NextIoTJson.cpp"]),
    ("crypto", ["crypto_test.cpp"], ["NextIoTEd25519.cpp"]),
    ("mqtt", ["mqtt_packet_test.cpp"], []),
    # The compact outbox (readings waiting to be sent)
    ("outbox", ["outbox_test.cpp"], ["NextIoTOutbox.cpp", "NextIoTJson.cpp"]),
    # ESP-NOW radio codec (AES-GCM itself is checked on the device by selfTest())
    ("radio", ["radio_test.cpp"], ["NextIoTRadio.cpp"]),
    # The UNO R4's own SHA-256 (CA fingerprints)
    ("sha256", ["sha256_test.cpp"], []),
]


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--compiler", default=shutil.which("g++") or shutil.which("clang++"))
    parser.add_argument("--no-sanitizers", action="store_true", help="for compilers without ASan/UBSan")
    args = parser.parse_args()
    if not args.compiler:
        parser.error("Install g++/clang++, or pass --compiler (zig is supported)")
    if not (LIBRARY / "NextIoT.h").is_file():
        parser.error(f"NextIoT for Arduino is not at {LIBRARY}")
    command = [args.compiler]
    if Path(args.compiler).stem == "zig":
        command.append("c++")
    flags = ["-std=c++17", "-O1", "-g", "-Wall", "-Wextra", "-Werror", "-I", str(HERE / "shim"), "-I", str(LIBRARY)]
    if not args.no_sanitizers and os.name != "nt":
        flags += ["-fsanitize=address,undefined", "-fno-sanitize-recover=all"]
    exe = ".exe" if os.name == "nt" else ""
    with tempfile.TemporaryDirectory(prefix="nextiot-protocol-") as directory:
        for name, test_files, library_files in SUITES:
            binary = Path(directory) / (name + exe)
            sources = [str(HERE / f) for f in test_files] + [str(LIBRARY / f) for f in library_files]
            subprocess.run(command + flags + sources + ["-o", str(binary)], check=True)
            subprocess.run([str(binary)], check=True)


if __name__ == "__main__":
    main()
