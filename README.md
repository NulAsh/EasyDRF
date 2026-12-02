# EasyDRF

This is a new project to update the WinDRM application, using the latest code from the DLL version, merged with the only available (older) code from the application version. The result is being updated to fix bugs and add features suitable for Shortwave broadcasting.

This Windows application program is an encoder and decoder for the HamDRM standard that is used for sending and receiving files over radio using COFDM modulation. The WinDRM code was based on the Dream DRM software, and has been modified to reduce it's bandwidth to 2.5kHz.

DRM stands for "Digital Radio Mondiale", and as this was certain to be trademarked, I decided to remove the term from the application name.

The application has been renamed to "EasyDRF" (Easy Digital Radio Files).

Daz Man 2021

## Saving a file to cassette

In the **Soundcard** menu, select **Wave Out** under **TX Output**. Click **TX File**, add your files, select **1 Instance**, and click **TX**. The recording appears in the `WaveOut` directory. Each export gets its own timestamped filename. Exporting the same named files in the same order with the same modem settings and callsign produces byte-identical WAV contents.

Start the receiver before playing the recording from the beginning. The normal lead-in gives it 5.6 seconds of modem signal to synchronize before the first file. **Long Leadin** extends this to 9.6 seconds. Each recording also includes the frames needed to recover the end of the last file.

## Command-line cassette encoder

Download a standalone build for [Linux x86-64](Release/easydrf-encode-linux-x86_64.tar.gz?raw=1) or [Windows x86-64](Release/easydrf-encode-windows-x86_64.zip?raw=1). Extract the archive and run the executable from a terminal.

`easydrf-encode` runs natively on Linux and Windows. It takes all settings on the command line and writes a 48 kHz, signed 16-bit recording. Choose WAV or lossless FLAC by the output extension. Both containers carry the same PCM. The default recording has identical left and right channels.

```sh
easydrf-encode -o game.wav GAME.BIN
easydrf-encode --channels 1 -o side-a.flac LOADER.BIN GAME.BIN
easydrf-encode --mode B --qam 16 --interleave long --rs 2 --lead-in long -o protected.flac GAME.BIN
easydrf-encode --help
```

Inputs are transmitted in the order given, with one copy and 9.6 seconds of acquisition signal by default. The original input limit is 512 KiB per file. The transmitted filename can be up to 80 bytes, including the `.lz` suffix when input compression is used. Use `--name` to override a single filename. The default `--compression auto` follows the desktop program's extension list. This input compression and the FLAC audio compression are independent.

### Build from source

On Manjaro or Arch Linux, install the dependencies and build from the repository root.

```sh
sudo pacman -S --needed base-devel pkgconf fftw flac xz
make -C console -j
./console/build/easydrf-encode -o game.flac GAME.BIN
```

On Debian or Ubuntu the corresponding packages are `build-essential pkg-config libfftw3-dev libflac-dev liblzma-dev`. On Windows, open an **MSYS2 UCRT64** shell and run the following commands from the repository root.

```sh
pacman -S --needed make mingw-w64-ucrt-x86_64-{gcc,pkgconf,fftw,flac,xz}
make -C console -j STATIC=1
./console/build/easydrf-encode.exe -o game.wav GAME.BIN
```

The Windows static build can run from PowerShell or Command Prompt. Use `python tests/check-console.py PATH_TO_ENCODER` with `flac` or `ffmpeg` on PATH to test container equivalence, reproducibility and error handling.
