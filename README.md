# PixelForge Studio — The Forge Edition

**Precision in every pixel.** Native image processing. Local by design.

PixelForge Studio is a C++17 image editor built with Qt 6 Widgets. Adjust one photograph, apply a recipe to a folder or trace the exact arithmetic behind an edge. Files stay on your machine.

**Development candidate** · Desktop 0.4.3-dev · CLI 0.4.2-dev

![Image Studio comparing a brightness change across the bundled landscape](website/media/adjust-1280.webp)

[Build instructions](BUILD.md) · [User guide](docs/STUDIO_GUIDE.md) · [Architecture](docs/FORGE_ARCHITECTURE.md) · [Learning guide](docs/LEARNING_GUIDE.md) · [Verification](docs/VERIFICATION.md) · [Limitations](docs/LIMITATIONS.md)

## Open the showcase

Open [the local website](website/index.html) in a browser. Its comparison, recording and Lab diagrams display results from the native application. The static site needs no build, API key or account. [Visit the live showcase](https://pixelforge.ashwinvibhuti2007.workers.dev).

## Desktop preview

[GitHub releases](https://github.com/AshwinVibhuti-1509/PixelForge/releases) · [Build from source](BUILD.md) · [Website download status](website/index.html#download)

The Windows x64 development preview is `PixelForge-Studio-0.4.3-dev-Windows-x64.zip` (30.9 MiB · 32,353,558 bytes · SHA-256 `416159571eea1c83d211088789d392b2b3e4a56c659200d688eeafea656a3319`). It is unsigned and remains a deployment candidate. The exact ZIP passed fresh isolated-process verification on the Windows 11 build PC, but a separate clean Windows PC has not been tested and owner redistribution approval is still pending. The website download control stays disabled until a verified public pre-release exists. When enabled, compare the ZIP with the release SHA256SUMS.txt using PowerShell `Get-FileHash` before extracting. Keep the DLLs and plugin folders together, open `PixelForge/START-HERE.txt`, use short paths and launch `pixelforge_gui.exe`.

## Five workspaces

| Workspace | Try this |
|---|---|
| Image Studio | Open the included landscape, adjust brightness and move the comparison divider. Apply or cancel the preview. |
| Batch Studio | Queue files and export a recipe to a separate folder. Completed files survive cancellation. |
| Forge Recipes | Reorder and disable steps, then save a reusable .pfr document. |
| Document Studio | Adjust contrast and threshold to separate ink from paper. |
| Forge Lab | Inspect (269, 44) in the landscape and trace a convolution one RGB channel at a time. |

## Get started

With GCC, Qt 6 Widgets and Test, Python 3, CMake and Ninja available, run these commands from the source root on Linux. The [build guide](BUILD.md) includes the Windows UCRT64 configuration and a Qt-free CLI build.

~~~sh
cmake -S . -B build-studio -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=g++ -DPIXELFORGE_BUILD_GUI=ON
cmake --build build-studio --parallel 2
ctest --test-dir build-studio --output-on-failure
./build-studio/gui/pixelforge_gui samples/comparison/original.png
~~~

## How an edit reaches disk

The native library in `src/` owns pixel storage and processing. Qt widgets in `gui/` present frames from a serial editor worker. RecipeDocument compiles ordered steps into FilterPipeline. EditingSession prepares a revision before committing it. BatchQueue runs serially on a separate worker. Staged publication protects existing destinations. See the [architecture](docs/FORGE_ARCHITECTURE.md) and [CLI examples](docs/FORGE_GUIDE.md).

## Verification and scope

Independent native Release execution passed 12 CTest suites, 214 image comparisons and 2,165 transaction and targeted assertions. Reviewed desktop evidence covers 15 suites including the native 12, and 30 distinct Qt methods. It includes Linux sanitizer runs, Windows short-path checks, a 24 MP Release workflow and bounded endurance runs. A fresh PF-DIST-M02 Windows UCRT64 Release build of the frozen inputs completed 74/74 steps without warnings and passed all 15 CTest suites with a short temporary directory. See the [engineering summary](docs/VERIFICATION.md).

Windows path and link restrictions, codec allocation limits, real displays and screen readers remain [documented limitations](docs/LIMITATIONS.md). The unsigned Windows x64 ZIP is a deployment candidate; fresh isolated-process checks of the exact ZIP passed on the build PC, but a separate clean Windows PC has not been tested. Public downloads await owner redistribution approval. Linux is source only. The first-party licence and branding await owner approval. See [third-party notices](THIRD_PARTY_LICENSES.md).

## Learn from the code

Start with the [pixel walkthrough](docs/LEARNING_GUIDE.md), follow the [curriculum](docs/FORGE_LEARNING.md), study the [kernel example](docs/LAB-R1.md) or check the [filter mathematics](docs/FILTERS.md). The regression suite is in `tests/`. The three landscape examples can be reproduced with `samples/make_comparison.py`.
