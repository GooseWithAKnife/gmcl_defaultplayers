# gmcl_defaultplayers

Client-side gmod binary module. Hooks the RecvProxy for `m_nModelIndex` and
rewrites every player slot netupdate to a precached fallback. 

Target: 64-bit gmod (x86-64 main branch). Output:
`gmcl_defaultplayers_win64.dll`.

## Build

build the `gmcl_defaultplayers` project in Release / x64.

## Install

Drops three files:

- `garrysmod/lua/bin/gmcl_defaultplayers_win64.dll`  the module
- `garrysmod/lua/autorun/client/defaultplayers.lua`  the lua loader

There is no API. Nothing to call from Lua, no console commands.
