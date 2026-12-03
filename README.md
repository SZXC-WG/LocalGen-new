<div align="center">

<img alt="Icon" src="https://github.com/SZXC-WG/LocalGen-new/blob/master/res/img/favicon.png?raw=true" height=128 />

<h1>Local Generals.io</h1>

![GitHub Created At](https://img.shields.io/github/created-at/SZXC-WG/LocalGen-new)
![GitHub Total Downloads](https://img.shields.io/github/downloads/SZXC-WG/LocalGen-new/total)
[![GitHub stars](https://img.shields.io/github/stars/SZXC-WG/LocalGen-new.svg?style=social)](https://github.com/SZXC-WG/LocalGen-new/stargazers)  
![GitHub last commit](https://img.shields.io/github/last-commit/SZXC-WG/LocalGen-new)
[![GitHub commit activity](https://img.shields.io/github/commit-activity/t/SZXC-WG/LocalGen-new?label=total%20commits)](https://github.com/SZXC-WG/LocalGen-new/commits)
[![GitHub contributors](https://img.shields.io/github/contributors/SZXC-WG/LocalGen-new)](https://github.com/SZXC-WG/LocalGen-new/contributors)  
[![GitHub Release](https://img.shields.io/github/v/release/SZXC-WG/LocalGen-new?label=latest%20stable)](https://github.com/SZXC-WG/LocalGen-new/releases/latest)
[![GitHub Release Date](https://img.shields.io/github/release-date/SZXC-WG/LocalGen-new?label=date)](https://github.com/SZXC-WG/LocalGen-new/releases/latest)  
[![GitHub Pre-Release](https://img.shields.io/github/v/release/SZXC-WG/LocalGen-new?include_prereleases&label=latest%20preview)](https://github.com/SZXC-WG/LocalGen-new/releases)
[![GitHub Pre-Release Date](https://img.shields.io/github/release-date-pre/SZXC-WG/LocalGen-new?label=date)](https://github.com/SZXC-WG/LocalGen-new/releases)

[![Qt Build](https://github.com/SZXC-WG/LocalGen-new/actions/workflows/qt-build.yml/badge.svg)](https://github.com/SZXC-WG/LocalGen-new/actions/workflows/qt-build.yml)
[![CodeQL](https://github.com/SZXC-WG/LocalGen-new/actions/workflows/codeql.yml/badge.svg)](https://github.com/SZXC-WG/LocalGen-new/actions/workflows/codeql.yml)
[![Ask DeepWiki](https://deepwiki.com/badge.svg)](https://deepwiki.com/SZXC-WG/LocalGen-new)

</div>

## Intro

Welcome to the **Local Generals.io (LocalGen)** project!

With LocalGen, you can now play **[generals.io](http://generals.io)** **entirely offline**!

Play immediately with **out-of-the-box** bots or challenge your friends over the **same LAN** network!

Interested? Get started by downloading **LocalGen** from the [releases page](http://github.com/SZXC-WG/LocalGen-new/releases).

Got a new idea or discovered a bug? We welcome contributions! Simply **open an issue or submit a pull request**, and we’ll get back to you as soon as possible.

To contribute your own bot, check out the instructions in the [contribution guide](./CONTRIBUTING.md) and the [bot README](./src/bots/README.md).

## [Releases (Changelog)](http://github.com/SZXC-WG/LocalGen-new/releases)

> [!IMPORTANT]
>
> If the provided Linux AppImage fails to run, try installing the OpenGL runtime:
>
> ```bash
> sudo apt install libopengl0
> ```

## Building the project

You'll need Qt 6.7+, CMake 3.19+, and Ninja 1.10+ installed under PATH. Run the following commands, using the actual Qt6 toolchain path on your system (typically `$QT_ROOT_DIR/lib/cmake/Qt6/qt.toolchain.cmake`):

```bash
cmake -B build -S . -G "Ninja Multi-Config" -DCMAKE_TOOLCHAIN_FILE=/path/to/qt.toolchain.cmake
cmake --build build --config Release
```

Then find the executable under `build/Release`.

> [!NOTE]
>
> On Windows, create a portable package with `windeployqt` after the build.
>
> On macOS, the build creates `build/Release/LocalGen-new.app`. To deploy Qt frameworks, sanitize the DMG copy, ad-hoc sign, and package it into a Finder-launchable DMG, run `bash scripts/package-macos-dmg.sh build/Release/LocalGen-new.app LocalGen-new.dmg`.
>
> Avoid `macdeployqt ... -dmg` here: recent Qt/macOS combinations can leave disallowed bundle metadata on copied frameworks, which breaks the app signature inside the generated DMG.

## Star History

<a href="https://www.star-history.com/?repos=szxc-wg%2Flocalgen-new&type=date&legend=top-left">
 <picture>
   <source media="(prefers-color-scheme: dark)" srcset="https://api.star-history.com/chart?repos=szxc-wg/localgen-new&type=date&theme=dark&legend=top-left" />
   <source media="(prefers-color-scheme: light)" srcset="https://api.star-history.com/chart?repos=szxc-wg/localgen-new&type=date&legend=top-left" />
   <img alt="Star History Chart" src="https://api.star-history.com/chart?repos=szxc-wg/localgen-new&type=date&legend=top-left" />
 </picture>
</a>

## Disclaimer

The "Local Generals.io" project (hereinafter referred to as "LocalGen") is an independent, open-source project developed by the SZXC-WG community. LocalGen is in no way affiliated with, associated with, endorsed by, sponsored by, or connected to `generals.io` or its original developers.

`generals.io`, along with its name, logo, and all associated assets, are the exclusive trademarks and properties of their respective owners. All rights to the original online game are reserved by them.

LocalGen is a strictly unofficial, fan-made tool designed for local, offline environments. Its primary purpose is to provide an isolated space for local gameplay, educational purposes, and AI/bot development. LocalGen does not connect to, interact with, or attempt to replicate the proprietary backend services of the official `generals.io` platform.

Please note:

- Any bugs, issues, or feature requests regarding LocalGen should be directed solely to the issue tracker of this repository and should not be reported to the `generals.io` support team.
- The use of LocalGen does not imply any endorsement by `generals.io`, nor does it grant any special rights or privileges on the official `generals.io` servers.
- Users must comply with the Terms of Service of `generals.io` when using the official platform. The developers of LocalGen bear no responsibility for how individual users choose to utilize this tool in relation to the original game.

By using LocalGen, you acknowledge and agree to this disclaimer.
