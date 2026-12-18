# Building on Windows

Run from the repository root

    .\build.ps1 -HostTest

PowerShell uses the prebuilt NXDK libraries in $HOME\Documents\nxdk and native
LLVM in C:\llvm\bin. Override with -Sdk and -LLVM. This avoids MSYS path
splitting in the workspace name. Asset conversion requires g++ on PATH even without -HostTest. The optional host test uses MSYS2 UCRT64
g++ and SDL2 on PATH. It renders BMPs without opening a window. It does
not execute Xbox code. Do not launch build/main.exe on Windows, it is the
intermediate Xbox binary.

The Xbox and host targets share viewer.cpp and compile the supplied
vendor/corsixth/rnc/rnc.cpp directly. blocks.h is the lookup table from
CorsixTH/Src/th_map.cpp. Map loading and simple sprite decoding follow
th_map.cpp and th_gfx.cpp respectively, under the MIT notice in blocks.h.
The fixed buffer sizes target this particular compressed CD dataset.
Only use trusted input. The source trees and original executables are unchanged.

## Lua scope

The vendored source is from https://www.lua.org/ftp/lua-5.4.8.tar.gz
(SHA-256 4f18ddae154e793e46eeab727c59ef1c0c0c2b744e7b94219710d76f530629ae).
Both builds use Lua's C89 configuration with 32-bit long and double precision.
NXDK uses SDL_strtod for decimal input. Further numeric compatibility
testing is needed before loading more scripts. The XBE stack is 256 KiB.

The build copies strict.lua, class.lua, date.lua, reputation.lua and endconditions.lua from vendor/corsixth/lua.
clock.lua returns the callback invoked by calendar.h. The loader accepts
trusted text scripts under 24 KiB each. The base, math, string, table,
coroutine and UTF-8 libraries are open. There is no package loader or
CorsixTH world bootstrap yet.
