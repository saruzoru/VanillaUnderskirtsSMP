# Vanilla Underskirts SMP

SKSE plugin for Skyrim SE/AE. Adds a body piece with skin and underwear under the opened armor skirts, for the player
and NPCs. Settings in `SKSE/Plugins/BodyUnderArmor.ini` or, with SKSE Menu Framework, in game (F1).
The plugin file is named `BodyUnderArmor.dll`.

Skyrim VR: built in, never run.

The meshes, textures, `BodyUnderArmor.esp` and `Fits.txt` are not in this repository. They come with the mod.

## Build

Requirements: Visual Studio 2022 (C++ desktop workload), CMake 3.25+, Ninja, vcpkg packages for the
`x64-windows-static-md` triplet: `spdlog`, `fmt`, `directxtk`, `directxmath`, `rapidcsv`.

1. Clone [CommonLibSSE-NG](https://github.com/alandtse/CommonLibSSE-NG) v16.7.0 into `extern/CommonLibSSE-NG`
   (or pass `-DBUA_COMMONLIB_DIR=<path>`).
2. From a VS x64 developer prompt:

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=<vcpkg>/scripts/buildsystems/vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x64-windows-static-md
cmake --build build --target BodyUnderArmor
```

Output: `build/BodyUnderArmor.dll`. Install layout:

```
SKSE/Plugins/BodyUnderArmor.dll
SKSE/Plugins/BodyUnderArmor.ini        (from BodyUnderArmor.ini)
```

## License

Copyright (C) 2026 Saruzoru

GPL-3.0-or-later. See [LICENSE](LICENSE). This program is distributed without any warranty.
Statically links CommonLibSSE-NG (GPL-3.0-or-later).
