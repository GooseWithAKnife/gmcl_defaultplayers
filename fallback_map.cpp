#include "fallback_map.hpp"

#include "allowlist.hpp"

#include <mutex>
#include <random>
#include <unordered_map>

namespace defaultplayers::fallback_map
{

namespace
{

std::mutex g_mutex;
std::unordered_map<int, int> g_picks;
std::mt19937 g_rng{ std::random_device{}() };

}

int PickIndex(int object_id)
{
	std::lock_guard<std::mutex> lock(g_mutex);
	auto it = g_picks.find(object_id);
	if (it != g_picks.end())
		return it->second;

	const auto& pool = allowlist::Fallbacks();
	if (pool.empty())
		return -1;

	std::uniform_int_distribution<int> dist(0, static_cast<int>(pool.size()) - 1);
	int idx = dist(g_rng);
	g_picks.emplace(object_id, idx);
	return idx;
}

void Reset()
{
	std::lock_guard<std::mutex> lock(g_mutex);
	g_picks.clear();
}

}
