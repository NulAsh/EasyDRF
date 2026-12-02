"""Exercise a built console encoder. Needs flac or ffmpeg to check decoded audio.

Pass a desktop wav-loopback executable as the second argument to also recover
every transmitted file through EasyDRF's real receiver (see check-wav.py).
"""
import itertools
import lzma
import shutil
import struct
import subprocess
import sys
import tempfile
import wave
from pathlib import Path

EXE = Path(sys.argv[1]).resolve()
RX = Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else None


def encode(folder, *args):
    subprocess.run([str(EXE), *args], cwd=folder, check=True, timeout=90)


def samples(path):
    with wave.open(str(path)) as w:
        assert w.getframerate() == 48000 and w.getsampwidth() == 2
        assert w.getnframes() % 19200 == 0
        return w.getnchannels(), w.readframes(w.getnframes())


def decode_flac(path):
    if shutil.which("flac"):
        command = ["flac", "--silent", "-d", "-f", "-o", "decoded.wav", path.name]
    else:
        command = ["ffmpeg", "-v", "error", "-y", "-i", path.name, "-c:a", "pcm_s16le", "decoded.wav"]
    subprocess.run(command, cwd=path.parent, check=True)
    return samples(path.parent / "decoded.wav")


def receive(folder, files, rs):
    subprocess.run([str(RX), "rx", "game.wav"], cwd=folder, check=True, timeout=90)
    names = sorted(folder.glob("received-*.name"))
    assert len(names) == len(files), names
    for i, (name, original) in enumerate(files.items(), 1):
        wire_name = name + ".lz" if name.endswith(".txt") else name
        assert (folder / f"received-{i}.name").read_text() == wire_name
        data = (folder / f"received-{i}.bin").read_bytes()
        if rs:
            blocks = len(data) // 255
            k = (224, 192, 160, 128)[rs-1]
            data = b"".join(data[i::blocks][:k] for i in range(blocks))
            header, = struct.unpack_from("<H", data, 16)
            assert data[:16] == b"EasyDRFHeader/|\x02"
            assert data[21:header] == wire_name.encode()
            assert int.from_bytes(data[18:21], "little") == len(original)
            data = data[header:]
        if name.endswith(".txt"):
            assert int.from_bytes(data[5:8], "little") == len(original)
            filters = [{"id": lzma.FILTER_LZMA1, "lc": 3, "lp": 0, "pb": 2,
                        "dict_size": int.from_bytes(data[1:5], "little")}]
            data = lzma.LZMADecompressor(format=lzma.FORMAT_RAW, filters=filters).decompress(data[8:])
        elif rs:
            assert not any(data[len(original):])
            data = data[:len(original)]
        assert data == original, name


def main(folder):
    files = {"GAME.BIN": bytes(range(256))*4, "A": b"\xe7", "EMPTY.BIN": b"", "readme.txt": b"EasyDRF cassette\n"*31}
    for name, data in files.items():
        (folder / name).write_bytes(data)
    encode(folder, "-o", "game.wav", *files)
    original = (folder / "game.wav").read_bytes()
    encode(folder, "--output=game.wav", *files)
    assert (folder / "game.wav").read_bytes() == original
    encode(folder, "-o", "game.FLAC", *files)
    stereo, pcm = samples(folder / "game.wav")
    assert stereo == 2 and any(pcm)
    assert decode_flac(folder / "game.FLAC") == (2, pcm)
    encode(folder, "--channels", "1", "--flac-level", "8", "-o", "mono.flac", *files)
    mono, channel = decode_flac(folder / "mono.flac")
    assert mono == 1 and channel[::2] == pcm[::4] and channel[1::2] == pcm[1::4]
    assert pcm[::4] == pcm[2::4] and pcm[1::4] == pcm[3::4]
    if RX:
        receive(folder, files, 0)
        modes = itertools.product("ABE", (4, 16, 64), ("short", "long"))
        for idx, (mode, qam, depth) in enumerate(modes):
            case = folder / f"{mode}-{qam}-{depth}"
            case.mkdir()
            subset = {"GAME.BIN": files["GAME.BIN"], "readme.txt": files["readme.txt"]}
            for name, data in subset.items():
                (case / name).write_bytes(data)
            rs = idx % 5
            encode(case, "--mode", mode, "--qam", str(qam), "--interleave", depth,
                   "--protection", ("low", "normal")[idx % 2], "--lead-in", "short",
                   "--bandwidth", ("2300", "2500")[(idx//2) % 2], "--rs", str(rs),
                   "--callsign", "CASS TEST", "-o", "game.wav", *subset)
            receive(case, subset, rs)
    (folder / "keep.wav").write_bytes(b"previous recording")
    (folder / "large.bin").write_bytes(bytes(524289))
    for args in (["--mode", "X", "A"], ["--lead-in", "-1", "A"], ["missing"],
                 ["large.bin"], ["--name", "one", "A", "GAME.BIN"], ["keep.wav"]):
        res = subprocess.run([str(EXE), "-o", "keep.wav", *args], cwd=folder)
        assert res.returncode != 0 and (folder / "keep.wav").read_bytes() == b"previous recording"
    print("Console encoder checks passed", flush=True)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        main(Path(tmp))
