<div align="center">
  <h1>Local Generals.io</h1>
  <a href="https://github.com/SZXC-WG/LocalGen-new/actions/workflows/build.yml?query=branch%3Av5.0"><img alt="MinGW Build" src="https://github.com/SZXC-WG/LocalGen-new/actions/workflows/build.yml/badge.svg?branch=v5.0" /></a>
  <a href="https://github.com/SZXC-WG/LocalGen-new/stargazers"><img alt="GitHub stars" src="https://img.shields.io/github/stars/SZXC-WG/LocalGen-new.svg?style=social" /></a>
  <a href="./LICENSE"><img alt="License: MIT" src="https://img.shields.io/badge/license-MIT-blue.svg" /></a>
  <h2>branch for version 5</h2>
  <h3>Note: This branch is licensed under the MIT License.</h3>
</div>

Welcome to Local Generals.io, branch for ver. 5.

This branch contains the source code of LocalGen Version 5. Its GUI is built with the [EGE Graphics library](https://xege.org) (v25.11), and the project builds as C++17 with MinGW-w64.

> [!IMPORTANT]
> **Version 5 is in maintenance mode.** LocalGen v6 — a cross-platform rewrite built with Qt 6.7+ and C++20 — is under active development on the [`master` branch](https://github.com/SZXC-WG/LocalGen-new/tree/master), with beta builds published on the [releases page](https://github.com/SZXC-WG/LocalGen-new/releases).
>
> Only security and critical bug fixes are accepted on `v5.0`. New features, bots, refactors, and documentation updates should target `master`; see the [v6 README](https://github.com/SZXC-WG/LocalGen-new/blob/master/README.md) and the [branch policy](https://github.com/SZXC-WG/LocalGen-new/blob/master/CONTRIBUTING.md#project-history--branch-policy).

> [!NOTE]
> Legacy v5 map files (`.lg`) can be opened in the v6 Map Creator and converted to v6's `.lgmp` format to be played there. See [Associated Files & Formats](https://github.com/SZXC-WG/LocalGen-new/blob/master/docs/associated-files.md).

## Build instructions

LocalGen v5 targets Windows and is built with [CMake](https://cmake.org/) 3.10+ and a C++17 MinGW-w64 toolchain.

> [!IMPORTANT]
> The EGE 25.11 prebuilt libraries use different MinGW-w64 ABI profiles per architecture: the x86_64 archive targets UCRT, so use the **UCRT64** environment in [MSYS2](https://www.msys2.org/); the i386 archive is built with TDM-GCC's SJLJ multilib toolchain, so use a 64-bit MinGW multilib compiler with `-m32` as described in the [EGE build guide](https://github.com/x-ege/xege/blob/master/BUILD.md) (`CC="gcc -m32"`, `CXX="g++ -m32"`, e.g. TDM-GCC-64). A native i686 GCC with DWARF exceptions cannot link the i386 archive.

### Building through command lines

First, check your [MinGW-w64](https://mingw-w64.org) installation and make sure it's on `PATH`.

Assuming you have cloned the project and switched to its directory in the terminal, initialize the EGE submodule:

> [!IMPORTANT]
> `ege/` is a git submodule pinned to the [EGE 25.11 SDK](https://github.com/x-ege/xege-sdk). Clone with `--recursive`, or fetch it afterwards, otherwise the EGE headers and the prebuilt `libgraphics.a` are missing:
>
> ```bash
> git submodule update --init --recursive
> ```

Then configure a Release build and compile the executable `LGen.exe`:

```bash
mkdir build
cd build
cmake .. -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build .
```

> [!TIP]
> `MinGW Makefiles` is a single-configuration generator, so the build type is fixed when CMake runs. Re-run `cmake .. -DCMAKE_BUILD_TYPE=Debug` (or configure a separate build directory) to switch to Debug.

> [!IMPORTANT]
>
> **For developers**  
> Please test in debug mode after making changes to the source code:
>
> ```bash
> cmake .. -DCMAKE_BUILD_TYPE=Debug
> cmake --build .
> ```

### If you use VS Code...

There is the [CMake Tools](https://marketplace.visualstudio.com/items?itemName=ms-vscode.cmake-tools) extension as an alternative for building the project.

`settings.json` is already configured to build with MinGW Makefiles. Please manually select the `GCC` compiler kit and set the variant to `Release` for compilation.

## Running

`LGen.exe` is written to `build/LGen.exe`. Run it from the repository root, or from a directory that contains the `maps/`, `sound/` and `img/` folders: they are opened relative to the working directory.

## Continuous integration

The [`MinGW Build`](.github/workflows/build.yml) workflow builds both supported architectures (x86_64 and i386) on every push to `v5.0` and on pull requests targeting it; documentation-only changes (`*.md`, `docs/**`) are skipped. Successful runs publish `LGen-windows-x86_64` and `LGen-windows-i386` artifacts containing `LGen.exe`, `LICENSE`, `font/`, `maps/` and `sound/`.

## Contributing

Please open an issue or a pull request against `v5.0` for bug fixes. New features, bots, and refactors belong on `master`; see the [Contributing Guide](https://github.com/SZXC-WG/LocalGen-new/blob/master/CONTRIBUTING.md). **Thank you for supporting LocalGen.**

## License

This branch is licensed under the [MIT License](./LICENSE).

LocalGen v6 on `master` is licensed under **GPL-3.0-or-later**; this branch remains under the MIT License.

The bundled **Quicksand** fonts in `font/` are licensed separately under the **SIL Open Font License 1.1** and are not covered by the MIT license.
