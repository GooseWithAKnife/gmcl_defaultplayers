#include "model_hook.hpp"

#include "x64_mmx_shim.hpp"

#include "allowlist.hpp"
#include "fallback_map.hpp"

#include <GarrysMod/FactoryLoader.hpp>
#include <GarrysMod/InterfacePointers.hpp>

#include <cdll_int.h>
#include <client_class.h>
#include <dt_recv.h>
#include <dt_common.h>
#include <engine/ivmodelinfo.h>

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>

#include <atomic>
#include <cstring>
#include <initializer_list>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace defaultplayers::model_hook
{

namespace
{

struct Saved
{
	RecvProp*      prop;
	RecvVarProxyFn original;
};

std::mutex               g_mutex;
std::vector<Saved>       g_saved;
std::unordered_map<const RecvProp*, RecvVarProxyFn> g_lookup;
IVModelInfoClient*       g_modelinfo = nullptr;
IVEngineClient*          g_engine    = nullptr;

std::vector<int>         g_fallback_indices;
Stats                    g_stats;
std::atomic<unsigned long long> g_swaps{0};
std::atomic<unsigned long long> g_passthroughs{0};

void ModelIndex_Detour(const CRecvProxyData* pData, void* pStruct, void* pOut)
{
	RecvVarProxyFn original = nullptr;
	{
		std::lock_guard<std::mutex> lock(g_mutex);
		auto it = g_lookup.find(pData->m_pRecvProp);
		if (it != g_lookup.end())
			original = it->second;
	}

	if (!original)
		return;

	if (!g_modelinfo)
	{
		original(pData, pStruct, pOut);
		return;
	}

	int max_players = g_engine ? g_engine->GetMaxClients() : 0;
	if (max_players <= 0)
		max_players = 128;

	bool is_player_slot = pData->m_ObjectID >= 1 && pData->m_ObjectID <= max_players;
	if (!is_player_slot)
	{
		original(pData, pStruct, pOut);
		return;
	}

	// Substitute a precached fallback index for player slots. Pool was
	// filtered at Install to positive indices only, so anything we write
	// resolves to a loaded studio model.
	int pick = fallback_map::PickIndex(pData->m_ObjectID);
	if (pick < 0 || pick >= static_cast<int>(g_fallback_indices.size()))
	{
		original(pData, pStruct, pOut);
		return;
	}
	int fallback_idx = g_fallback_indices[pick];
	if (fallback_idx <= 0)
	{
		original(pData, pStruct, pOut);
		return;
	}
	g_swaps.fetch_add(1, std::memory_order_relaxed);
	CRecvProxyData patched = *pData;
	patched.m_Value.m_Int = fallback_idx;
	original(&patched, pStruct, pOut);
}

void CollectFromTable(RecvTable* table, std::vector<RecvProp*>& out,
                      std::unordered_set<RecvTable*>& visited)
{
	if (!table || !visited.insert(table).second)
		return;
	for (int i = 0; i < table->m_nProps; ++i)
	{
		RecvProp* p = &table->m_pProps[i];
		if (!p || !p->m_pVarName)
			continue;
		if (std::strcmp(p->m_pVarName, "m_nModelIndex") == 0)
			out.push_back(p);
		if (RecvTable* child = p->GetDataTable())
			CollectFromTable(child, out, visited);
	}
}

using CreateInterfaceFn = void* (*)(const char*, int*);

CreateInterfaceFn FindFactory(std::initializer_list<const char*> candidates, std::string* found)
{
	for (const char* name : candidates)
	{
		HMODULE mod = GetModuleHandleA(name);
		if (!mod)
			continue;
		FARPROC proc = GetProcAddress(mod, "CreateInterface");
		if (!proc)
			continue;
		if (found)
			*found = name;
		return reinterpret_cast<CreateInterfaceFn>(proc);
	}
	return nullptr;
}

template <class T>
T* ResolveInterface(CreateInterfaceFn factory, std::initializer_list<const char*> versions)
{
	if (!factory)
		return nullptr;
	for (const char* ver : versions)
	{
		int rc = 0;
		void* p = factory(ver, &rc);
		if (p)
			return static_cast<T*>(p);
	}
	return nullptr;
}

void PrecacheFallbacks()
{
	g_fallback_indices.clear();
	const auto& pool = allowlist::Fallbacks();
	std::vector<int> raw;
	raw.reserve(pool.size());
	for (const std::string& name : pool)
	{
		int idx = g_modelinfo->GetModelIndex(name.c_str());
		if (idx <= 0 && g_engine)
			g_engine->LoadModel(name.c_str(), false);
		if (idx <= 0)
			idx = g_modelinfo->GetModelIndex(name.c_str());
		if (idx <= 0)
			idx = g_modelinfo->GetModelClientSideIndex(name.c_str());
		raw.push_back(idx);
	}

	// Drop anything that didn't get a positive index. Dynamic client-only
	// negatives load async and PostDataUpdate treats them as no model,
	// which renders invisible.
	std::vector<std::string> good_names;
	for (std::size_t i = 0; i < raw.size(); ++i)
	{
		if (raw[i] > 0)
		{
			g_fallback_indices.push_back(raw[i]);
			good_names.push_back(pool[i]);
		}
	}

	allowlist::SetFallbackPool(std::move(good_names));

	g_stats.fallbacks_precached = g_fallback_indices.size();
	g_stats.fallbacks_total = pool.size();
	if (!g_fallback_indices.empty())
	{
		g_stats.first_name = allowlist::Fallbacks().front();
		g_stats.first_index = g_fallback_indices.front();
	}
}

}

bool Install()
{
	g_stats = Stats{};
	g_swaps = 0;
	g_passthroughs = 0;

	std::string client_mod, engine_mod;
	CreateInterfaceFn client_factory = FindFactory(
		{ "client.dll", "client_client.dll", "client64.dll" }, &client_mod);
	CreateInterfaceFn engine_factory = FindFactory(
		{ "engine.dll", "engine_client.dll", "engine64.dll" }, &engine_mod);

	if (!client_factory)
	{
		g_stats.status = "client CreateInterface not found (client.dll/client_client.dll/client64.dll)";
		return false;
	}
	if (!engine_factory)
	{
		g_stats.status = "engine CreateInterface not found (engine.dll/engine_client.dll/engine64.dll)";
		return false;
	}

	IBaseClientDLL* client = ResolveInterface<IBaseClientDLL>(client_factory,
		{ "VClient017", "VClient018", "VClient016", "VClient015" });
	if (!client)
	{
		g_stats.status = std::string("IBaseClientDLL VClient017/18/16/15 not returned by ") + client_mod;
		return false;
	}

	g_modelinfo = ResolveInterface<IVModelInfoClient>(engine_factory,
		{ "VModelInfoClient006", "VModelInfoClient005", "VModelInfoClient004" });
	if (!g_modelinfo)
	{
		g_stats.status = std::string("IVModelInfoClient V006/5/4 not returned by ") + engine_mod;
		return false;
	}

	g_engine = InterfacePointers::VEngineClient();
	if (!g_engine)
	{
		int rc = 0;
		g_engine = static_cast<IVEngineClient*>(engine_factory("VEngineClient015", &rc));
		if (!g_engine)
			g_engine = static_cast<IVEngineClient*>(engine_factory("VEngineClient014", &rc));
		if (!g_engine)
			g_engine = static_cast<IVEngineClient*>(engine_factory("VEngineClient013", &rc));
	}

	PrecacheFallbacks();

	std::vector<RecvProp*> targets;
	std::unordered_set<RecvTable*> visited;
	for (ClientClass* cc = client->GetAllClasses(); cc; cc = cc->m_pNext)
		CollectFromTable(cc->m_pRecvTable, targets, visited);

	if (targets.empty())
	{
		g_stats.status = "no m_nModelIndex RecvProps found (GetAllClasses returned nothing?)";
		return false;
	}

	std::lock_guard<std::mutex> lock(g_mutex);
	std::size_t swapped = 0;
	for (RecvProp* p : targets)
	{
		if (g_lookup.count(p))
			continue;
		RecvVarProxyFn orig = p->GetProxyFn();
		if (!orig || orig == &ModelIndex_Detour)
			continue;
		g_saved.push_back({ p, orig });
		g_lookup.emplace(p, orig);
		p->SetProxyFn(&ModelIndex_Detour);
		++swapped;
	}

	g_stats.proxies_hooked = swapped;
	g_stats.status = swapped > 0 ? "installed" : "no proxies to swap";
	return swapped > 0;
}

void Uninstall()
{
	std::lock_guard<std::mutex> lock(g_mutex);
	for (const Saved& s : g_saved)
	{
		if (s.prop && s.original)
			s.prop->SetProxyFn(s.original);
	}
	g_saved.clear();
	g_lookup.clear();
	g_fallback_indices.clear();
	g_modelinfo = nullptr;
	g_engine = nullptr;
}

Stats Snapshot()
{
	Stats s = g_stats;
	s.swaps = g_swaps.load(std::memory_order_relaxed);
	s.passthroughs = g_passthroughs.load(std::memory_order_relaxed);
	return s;
}

}
