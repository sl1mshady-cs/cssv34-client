# Building cssv34-client (NOTE: needs some tests, build commands not tested)
---

## 1. Clone the repository

Clone the repository with its submodules:

```bash
git clone --recursive https://github.com/sl1mshady-cs/cssv34-client
cd cssv34-client
```

If the repository was cloned without submodules:

```bash
git submodule update --init --recursive
```

## 2. Dependencies

### Windows

Install:

- Visual Studio with the **Desktop development with C++** workload.
- MSVC x64 toolchain.
- CMake.
- Ninja.

The CI workflow uses the MSVC x64 environment and Ninja.

### Linux (Ubuntu / Debian)

Install the build tools and libraries:

```bash
sudo apt-get update
sudo apt-get install -y \
  cmake ninja-build build-essential pkg-config \
  libopus-dev libspeex-dev libopenal-dev \
  libpng-dev libjpeg-dev libfreetype6-dev libfontconfig1-dev \
  libcurl4-gnutls-dev libsdl2-dev \
  zlib1g-dev libbz2-dev libedit-dev
```

The Linux tools-only CI job installs `ninja-build` and `zlib1g-dev`.

### Android

Install the Android NDK and Ninja. The CI workflow uses the NDK toolchain file exposed through `ANDROID_NDK_LATEST_HOME`.

For a local build, set `ANDROID_NDK_HOME` to the NDK installation directory, for example:

```bash
export ANDROID_NDK_HOME=/path/to/android-ndk
```

The Android target in CI is **arm64-v8a**, with minimum platform **android-23**.

## 3. Epic Online Services (EOS) SDK

EOS support is optional for local builds. To enable EOS P2P networking and avatar support, provide the SDK under `src/common/` using this layout:

- `src/common/eos_pc/` — Windows and Linux SDK files (`Include/`, `Lib/`, and `Bin/`).
- `src/common/eos_android/` — Android SDK files (`Include/` and `Bin/arm64-v8a/`).

For Android, the native libraries are distributed inside the SDK `.aar` files; the archive can be inspected to locate the libraries under `jniLibs`.

If the SDK directories are absent, CMake can configure the project with EOS support disabled and print a warning.

---

## 4. CMake options

The following options are used by the build configuration. Defaults shown here are the documented project defaults; check the CMake configuration if an option's default has changed.

| Option | Default | Description |
|---|---:|---|
| `-DGAMES=cstrike` | `cstrike` | Select the game/mod target (for example, `cstrike`, `hl2`, or `hl2mp`). |
| `-DDEDICATED=ON` | `OFF` | Build the dedicated server (SRCDS) instead of the client. |
| `-DTOOLS=ON` | `OFF` | Build command-line tools such as `vpk` and `kv1to3`. |
| `-DTOGLES=ON` | `OFF` | Enable the ToGLES translation layer; required for Android. |
| `-DSPEEX=ON` | `OFF` | Enable the Speex voice codec. |
| `-DOPUS=ON` | `OFF` | Enable the Opus voice codec. |
| `-DDISABLE_WARNS=ON` | `OFF` | Suppress compiler warnings during compilation. |
| `-DCMAKE_INTERPROCEDURAL_OPTIMIZATION=ON` | `OFF` | Enable link-time optimization (LTO) where supported. |
| `-DGAME_INSTALL_DIR=<path>` | `../game` | Set the destination used by the project's install rules. |
| `-DAUTO_INSTALL_ON_BUILD=OFF` | Project-defined | Disable automatic installation during the build; the workflow runs `cmake --install` explicitly. |

---

## 5. Windows x64

Open **Developer PowerShell** for Visual Studio with the x64 MSVC environment active.

### Client

```powershell
$outDir = (Resolve-Path .).Path + "\game\win64"

cmake -S src -B src/build -G Ninja `
  -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=ON `
  -DSPEEX=ON `
  -DOPUS=ON `
  -DGAMES=cstrike `
  -DDISABLE_WARNS=ON `
  -DAUTO_INSTALL_ON_BUILD=OFF `
  -DGAME_INSTALL_DIR="$outDir" `
  -DCMAKE_INSTALL_PREFIX="$outDir"

cmake --build src/build --parallel
cmake --install src/build --config Release
```

The CI workflow rebuilds `libjpeg`, `libpng`, and `speex` with MSVC `/GL` before enabling LTO. If you enable `CMAKE_INTERPROCEDURAL_OPTIMIZATION=ON` locally, the corresponding static libraries must also be built with a compatible `/GL` setting and the same MSVC toolset. Otherwise, disable LTO by removing that option.

### Dedicated Server (SRCDS)

```powershell
$outDir = (Resolve-Path .).Path + "\game\windows_srcds"

cmake -S src -B src/build-srcds -G Ninja `
  -DCMAKE_BUILD_TYPE=Release `
  -DDEDICATED=ON `
  -DSPEEX=ON `
  -DOPUS=ON `
  -DGAMES=cstrike `
  -DDISABLE_WARNS=ON `
  -DAUTO_INSTALL_ON_BUILD=OFF `
  -DGAME_INSTALL_DIR="$outDir" `
  -DCMAKE_INSTALL_PREFIX="$outDir"

cmake --build src/build-srcds --parallel
cmake --install src/build-srcds --config Release
```

### Tools (`vpk`, `kv1to3`)

```powershell
$outDir = (Resolve-Path .).Path + "\game\windows_tools"

cmake -S src -B src/build-tools -G Ninja `
  -DCMAKE_BUILD_TYPE=Release `
  -DTOOLS=ON `
  -DDISABLE_WARNS=ON `
  -DAUTO_INSTALL_ON_BUILD=OFF `
  -DGAME_INSTALL_DIR="$outDir" `
  -DCMAKE_INSTALL_PREFIX="$outDir"

cmake --build src/build-tools --parallel
cmake --install src/build-tools --config Release
```

---

## 6. Linux x86_64

These commands target Ubuntu/Debian-like distributions and use Ninja.

### Dedicated Server (SRCDS)

```bash
OUT_DIR="$PWD/game/linux_srcds"

cmake -S src -B src/build-linux-srcds -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DDEDICATED=ON \
  -DGAMES=cstrike \
  -DDISABLE_WARNS=ON \
  -DAUTO_INSTALL_ON_BUILD=OFF \
  -DGAME_INSTALL_DIR="$OUT_DIR" \
  -DCMAKE_INSTALL_PREFIX="$OUT_DIR"

cmake --build src/build-linux-srcds -j"$(nproc)"
cmake --install src/build-linux-srcds
```

### Tools (`vpk`, `kv1to3`)

```bash
OUT_DIR="$PWD/game/linux_tools"

cmake -S src -B src/build-linux-tools -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DTOOLS=ON \
  -DDISABLE_WARNS=ON \
  -DAUTO_INSTALL_ON_BUILD=OFF \
  -DGAME_INSTALL_DIR="$OUT_DIR" \
  -DCMAKE_INSTALL_PREFIX="$OUT_DIR"

cmake --build src/build-linux-tools -j"$(nproc)"
cmake --install src/build-linux-tools
```

### Linux client (local build) (not tested)

```bash
OUT_DIR="$PWD/game/linux_amd64"

cmake -S src -B src/build-linux-client -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DSPEEX=ON \
  -DOPUS=ON \
  -DGAMES=cstrike \
  -DDISABLE_WARNS=ON \
  -DAUTO_INSTALL_ON_BUILD=OFF \
  -DGAME_INSTALL_DIR="$OUT_DIR" \
  -DCMAKE_INSTALL_PREFIX="$OUT_DIR"

cmake --build src/build-linux-client -j"$(nproc)"
cmake --install src/build-linux-client
```

---

## 7. Android arm64-v8a

### Build on Linux

```bash
export ANDROID_NDK_HOME=/path/to/android-ndk
OUT_DIR="$PWD/game/android_arm64"

cmake -S src -B src/build-android -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" \
  -DANDROID_ABI=arm64-v8a \
  -DANDROID_PLATFORM=android-23 \
  -DCMAKE_BUILD_TYPE=Release \
  -DTOGLES=ON \
  -DSPEEX=ON \
  -DOPUS=ON \
  -DGAMES=cstrike \
  -DDISABLE_WARNS=ON \
  -DAUTO_INSTALL_ON_BUILD=OFF \
  -DGAME_INSTALL_DIR="$OUT_DIR" \
  -DCMAKE_INSTALL_PREFIX="$OUT_DIR"

cmake --build src/build-android -j"$(nproc)"
cmake --install src/build-android
```

### Build natively on Windows

```powershell
$ndk = "C:\Android\android-ndk"
$outDir = (Resolve-Path .).Path + "\game\android_arm64"

cmake -S src -B src/build-android -G Ninja `
  -DCMAKE_TOOLCHAIN_FILE="$ndk/build/cmake/android.toolchain.cmake" `
  -DANDROID_ABI=arm64-v8a `
  -DANDROID_PLATFORM=android-23 `
  -DCMAKE_BUILD_TYPE=Release `
  -DTOGLES=ON `
  -DSPEEX=ON `
  -DOPUS=ON `
  -DGAMES=cstrike `
  -DDISABLE_WARNS=ON `
  -DAUTO_INSTALL_ON_BUILD=OFF `
  -DGAME_INSTALL_DIR="$outDir" `
  -DCMAKE_INSTALL_PREFIX="$outDir"

cmake --build src/build-android --parallel
cmake --install src/build-android --config Release
```
