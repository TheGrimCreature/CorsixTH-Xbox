#pragma once
#include <lua.hpp>
#ifdef NXDK
#include <xboxkrnl/xboxkrnl.h>
#endif

// Values are in KiB. Host runs use zero for Xbox-only telemetry.
static int freeKiB() {
#ifdef NXDK
  MM_STATISTICS stats = {};
  stats.Length = sizeof stats;
  if (MmQueryStatistics(&stats) == 0) return stats.AvailablePages * 4;
#endif
  return 0;
}

struct Calendar {
  lua_State* vm = nullptr;
  int year = 1, month = 1, day = 1, hour = 0;
  int before = 0, after = 0, available = 0, heap = 0;
  Uint32 remainder = 0;
  char message[256] = {};

  static int setup(lua_State* L) {
    const luaL_Reg libs[] = {{"_G", luaopen_base},
                             {"math", luaopen_math},
                             {"table", luaopen_table},
                             {"string", luaopen_string},
                             {"coroutine", luaopen_coroutine},
                             {"utf8", luaopen_utf8}};
    for (auto& lib : libs) {
      luaL_requiref(L, lib.name, lib.func, 1);
      lua_pop(L, 1);
    }
    const char* files[] = {ROOT "strict.lua",    ROOT "class.lua",
                           ROOT "date.lua",      ROOT "reputation.lua",
                           ROOT "freebuild.lua", ROOT "endconditions.lua",
                           ROOT "clock.lua"};
    for (const char* path : files) {
      static char source[24576];
      lua_settop(L, 0);
      size_t size = readAsset(path, source, sizeof source);
      if (!size) return luaL_error(L, "Read failed: %s", path);
      if (luaL_loadbufferx(L, source, size, path, "t") != LUA_OK)
        return lua_error(L);
      lua_call(L, 0, 1);
    }
    luaL_checktype(L, -1, LUA_TFUNCTION);
    return 1;
  }

  bool freeBuild(bool enabled) {
    if (enabled) {
      lua_getglobal(vm, "start_free_build");
      if (lua_pcall(vm, 0, 1, 0) != LUA_OK) return report();
    } else
      lua_pushnil(vm);
    lua_setfield(vm, LUA_REGISTRYINDEX, "xbox.freebuild");
    return true;
  }

  bool report() {
    const char* detail = lua_tostring(vm, -1);
    SDL_snprintf(message, sizeof message, "Lua: %.230s",
                 detail ? detail : "unknown error");
    return false;
  }

  bool init() {
    before = freeKiB();
    vm = luaL_newstate();
    if (!vm) {
      strcpy(message, "Lua allocation failed");
      return false;
    }
    lua_pushcfunction(vm, setup);
    if (lua_pcall(vm, 0, 1, 0) != LUA_OK) return report();
    // Keep the clock closure rooted at stack index 1 between calls.
    lua_gc(vm, LUA_GCCOLLECT);
    after = freeKiB();
    return tick(0, true);
  }

  bool tick(int hours, bool reset = false) {
    if (reset) remainder = 0;
    lua_pushvalue(vm, 1);
    lua_pushinteger(vm, hours);
    lua_pushboolean(vm, reset);
    if (lua_pcall(vm, 2, 4, 0) != LUA_OK) return report();
    int* fields[] = {&year, &month, &day, &hour};
    for (int i = 0; i < 4; ++i) {
      if (!lua_isinteger(vm, 2 + i)) {
        strcpy(message, "Lua calendar returned an invalid date");
        return false;
      }
      *fields[i] = int(lua_tointeger(vm, 2 + i));
    }
    lua_settop(vm, 1);
    heap = lua_gc(vm, LUA_GCCOUNT);
    available = freeKiB();
    return true;
  }

  bool advance(Uint32 ms, bool fast, bool& changed) {
    remainder += ms * (fast ? 10 : 1);
    int hours = int(remainder / 100);
    remainder %= 100;
    changed = hours != 0;
    return !changed || tick(hours);
  }

  void close() {
    if (vm) lua_close(vm);
    vm = nullptr;
  }
};
