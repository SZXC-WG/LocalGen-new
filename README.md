<div align="center">
  <h1>Local Generals.io</h1>
  <a href="http://github.com/SZXC-WG/LocalGen-new/releases"><img alt="GitHub release" src="https://img.shields.io/github/release/SZXC-WG/LocalGen-new.svg" /></a>
  <a href="http://github.com/SZXC-WG/LocalGen-new/releases"><img alt="GitHub Release Date" src="https://img.shields.io/github/release-date/SZXC-WG/LocalGen-new.svg" /></a>
  <a href="http://github.com/SZXC-WG/LocalGen-new/stargazers"><img alt="GitHub stars" src="https://img.shields.io/github/stars/SZXC-WG/LocalGen-new.svg?style=social" /></a>
  <h2>branch for version 5</h2>
  <h3>Note: This branch is licensed under the MIT License.</h3>
</div>

Welcome to Local Generals.io, branch for ver. 5.

This branch contains the source code and (some) documentation of LocalGen Version 5.

GUI here is built with [EGE Graphics library](http://xege.org) (v24.04).

To contribute to this project, please create an issue or create a pull request. **Thank you for supporting LocalGen.**

> LocalGen will soon start the development of version 6. This branch's going to long-term maintenence.

## Build instructions

LocalGen v5 is built using [CMake](https://cmake.org/). Make sure it's installed on your system before building.

### Building through command lines

First, check your [MinGW-w64](https://mingw-w64.org/) installation and make sure it's on PATH.

Assuming you have cloned the project and switched to its directory in the terminal, initialize with the following command:

> [!IMPORTANT]
> `ege/` is a git submodule pinned to the [EGE 24.04 SDK](https://github.com/x-ege/xege-sdk). Clone with `--recursive`, or fetch it afterwards, otherwise the EGE headers and the prebuilt `libgraphics.a` are missing:
>
> ```bash
> git submodule update --init --recursive
> ```

```bash
mkdir build
cd build
cmake .. -G "MinGW Makefiles"
```

> [!TIP]
> Initializing more than once is not necessary, unless `CMakeLists.txt` is changed.

Finally, build the executable `LGen.exe`:

```bash
cmake --build . --config Release
```

> [!IMPORTANT]
>
> **For developers**  
> Please test in debug mode after making changes to the source code:
>
> ```bash
> cmake --build .
> ```

### If you use VS Code...

There is the [CMake Tools](https://marketplace.visualstudio.com/items?itemName=ms-vscode.cmake-tools) extension as an alternative for building the project.

`settings.json` is already configured to build with MinGW Makefiles. Please manually select the `GCC` compiler kit and set variant to `Release` for compilation.

## Known issues

- Web mode may not work when using speed 1. Try 2 or higher.
