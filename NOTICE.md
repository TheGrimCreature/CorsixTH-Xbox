# Third-party notices

- **[CorsixTH](https://github.com/CorsixTH/CorsixTH)** uses MIT terms for its own code. [The project notice](vendor/corsixth/LICENSE.txt) preserves the contributor list and terms from the supplied source snapshot. The five scripts in `vendor/corsixth/lua` come from `CorsixTH/Lua` and retain individual copyright notices. The snapshot did not include a Git revision.
- The map table in `blocks.h` comes from `CorsixTH/Src/th_map.cpp`. The renderer, converter, sound extraction and room logic draw on CorsixTH's map, graphics, audio and Lua implementations. The supplied upstream license also describes libraries used by desktop CorsixTH. This port includes only the source subset described here.
- **RNC decompression** comes from CorsixTH's `libs/rnc`. The [Simon Tatham notice](RNC-LICENSE.txt) and the original notices in [rnc.cpp](vendor/corsixth/rnc/rnc.cpp) and [rnc.h](vendor/corsixth/rnc/rnc.h) are retained.
- **[Lua 5.4.8](https://www.lua.org/)** is included under its [MIT terms](LUA-LICENSE.txt). See [lua.h](vendor/lua-5.4.8/src/lua.h) for the original notice.
- **[NXDK](https://github.com/XboxDev/nxdk)** and **[SDL](https://github.com/libsdl-org/SDL)** are external build dependencies. Review the notices for the linked versions before distributing binaries.

The repository excludes original game data and converted game assets. The Xbox port is an independent fan project.
