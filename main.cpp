#include "allowlist.hpp"
#include "fallback_map.hpp"
#include "model_hook.hpp"

#include <GarrysMod/Lua/Interface.h>

#include <cstdio>
#include <string>

namespace
{

using GarrysMod::Lua::ILuaBase;

std::string ResolveListPath()
{
	const char* candidates[] = {
		"garrysmod/data/defaultplayers_list.txt",
		"data/defaultplayers_list.txt",
	};
	for (const char* c : candidates)
	{
		std::FILE* f = std::fopen(c, "rb");
		if (f)
		{
			std::fclose(f);
			return c;
		}
	}
	return {};
}

void ConsolePrint(ILuaBase* LUA, const std::string& msg)
{
	LUA->PushSpecial(GarrysMod::Lua::SPECIAL_GLOB);
	LUA->GetField(-1, "print");
	LUA->PushString(msg.c_str());
	LUA->Call(1, 0);
	LUA->Pop();
}

LUA_FUNCTION(Lua_Stats)
{
	auto s = defaultplayers::model_hook::Snapshot();
	char buf[256];
	std::snprintf(buf, sizeof(buf),
		"[defaultplayers] status=%s hooked=%zu precached=%zu/%zu blocks=%llu passthroughs=%llu",
		s.status.c_str(),
		s.proxies_hooked,
		s.fallbacks_precached,
		s.fallbacks_total,
		s.swaps,
		s.passthroughs);
	LUA->PushSpecial(GarrysMod::Lua::SPECIAL_GLOB);
	LUA->GetField(-1, "print");
	LUA->PushString(buf);
	LUA->Call(1, 0);
	LUA->Pop();
	return 0;
}

LUA_FUNCTION(Lua_Pick)
{
	int ent = static_cast<int>(LUA->CheckNumber(1));
	const auto& pool = defaultplayers::allowlist::Fallbacks();
	int idx = defaultplayers::fallback_map::PickIndex(ent);
	if (idx < 0 || pool.empty())
	{
		LUA->PushString("models/player/kleiner.mdl");
		return 1;
	}
	LUA->PushString(pool[idx % pool.size()].c_str());
	return 1;
}

LUA_FUNCTION(Lua_Allowed)
{
	const char* name = LUA->CheckString(1);
	std::string norm = defaultplayers::allowlist::Normalize(name ? name : "");
	LUA->PushBool(defaultplayers::allowlist::IsAllowed(norm));
	return 1;
}

LUA_FUNCTION(Lua_ResetPicks)
{
	defaultplayers::fallback_map::Reset();
	return 0;
}

LUA_FUNCTION(Lua_List)
{
	const auto& pool = defaultplayers::allowlist::Fallbacks();
	LUA->CreateTable();
	for (std::size_t i = 0; i < pool.size(); ++i)
	{
		LUA->PushNumber(static_cast<double>(i + 1));
		LUA->PushString(pool[i].c_str());
		LUA->SetTable(-3);
	}
	return 1;
}

}

GMOD_MODULE_OPEN()
{
	std::string list = ResolveListPath();
	defaultplayers::allowlist::Load(list);
	defaultplayers::fallback_map::Reset();
	defaultplayers::model_hook::Install();
	auto s = defaultplayers::model_hook::Snapshot();

	char buf[512];
	std::snprintf(buf, sizeof(buf),
		"[defaultplayers] load: %s | list=%s (%zu) | hooked=%zu | precached=%zu/%zu | %s=%d",
		s.status.c_str(),
		list.empty() ? "embedded" : list.c_str(),
		defaultplayers::allowlist::Size(),
		s.proxies_hooked,
		s.fallbacks_precached,
		s.fallbacks_total,
		s.first_name.c_str(),
		s.first_index);
	ConsolePrint(LUA, buf);

	LUA->PushSpecial(GarrysMod::Lua::SPECIAL_GLOB);
	LUA->CreateTable();

	LUA->PushCFunction(Lua_Stats);
	LUA->SetField(-2, "stats");

	LUA->PushCFunction(Lua_Pick);
	LUA->SetField(-2, "pick");

	LUA->PushCFunction(Lua_Allowed);
	LUA->SetField(-2, "allowed");

	LUA->PushCFunction(Lua_ResetPicks);
	LUA->SetField(-2, "reset");

	LUA->PushCFunction(Lua_List);
	LUA->SetField(-2, "list");

	LUA->SetField(-2, "defaultplayers");
	LUA->Pop();

	return 0;
}

GMOD_MODULE_CLOSE()
{
	defaultplayers::model_hook::Uninstall();
	defaultplayers::fallback_map::Reset();
	return 0;
}
