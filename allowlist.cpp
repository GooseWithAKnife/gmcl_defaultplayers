#include "allowlist.hpp"

#include <array>
#include <cctype>
#include <fstream>
#include <unordered_set>

namespace defaultplayers::allowlist
{

namespace
{

constexpr std::array<const char*, 87> kEmbedded = {
	"models/player/alyx.mdl",
	"models/player/barney.mdl",
	"models/player/breen.mdl",
	"models/player/charple.mdl",
	"models/player/p2_chell.mdl",
	"models/player/combine_soldier.mdl",
	"models/player/combine_super_soldier.mdl",
	"models/player/combine_soldier_prisonguard.mdl",
	"models/player/corpse1.mdl",
	"models/player/arctic.mdl",
	"models/player/gasmask.mdl",
	"models/player/guerilla.mdl",
	"models/player/leet.mdl",
	"models/player/phoenix.mdl",
	"models/player/riot.mdl",
	"models/player/swat.mdl",
	"models/player/urban.mdl",
	"models/player/dod_american.mdl",
	"models/player/dod_german.mdl",
	"models/player/eli.mdl",
	"models/player/Group01/female_01.mdl",
	"models/player/Group01/female_02.mdl",
	"models/player/Group01/female_03.mdl",
	"models/player/Group01/female_04.mdl",
	"models/player/Group01/female_05.mdl",
	"models/player/Group01/female_06.mdl",
	"models/player/Group03/female_01.mdl",
	"models/player/Group03/female_02.mdl",
	"models/player/Group03/female_03.mdl",
	"models/player/Group03/female_04.mdl",
	"models/player/Group03/female_05.mdl",
	"models/player/Group03/female_06.mdl",
	"models/player/gman_high.mdl",
	"models/player/hostage/hostage_01.mdl",
	"models/player/hostage/hostage_02.mdl",
	"models/player/hostage/hostage_03.mdl",
	"models/player/hostage/hostage_04.mdl",
	"models/player/kleiner.mdl",
	"models/player/magnusson.mdl",
	"models/player/Group01/male_01.mdl",
	"models/player/Group01/male_02.mdl",
	"models/player/Group01/male_03.mdl",
	"models/player/Group01/male_04.mdl",
	"models/player/Group01/male_05.mdl",
	"models/player/Group01/male_06.mdl",
	"models/player/Group01/male_07.mdl",
	"models/player/Group01/male_08.mdl",
	"models/player/Group01/male_09.mdl",
	"models/player/Group03/male_01.mdl",
	"models/player/Group03/male_02.mdl",
	"models/player/Group03/male_03.mdl",
	"models/player/Group03/male_04.mdl",
	"models/player/Group03/male_05.mdl",
	"models/player/Group03/male_06.mdl",
	"models/player/Group03/male_07.mdl",
	"models/player/Group03/male_08.mdl",
	"models/player/Group03/male_09.mdl",
	"models/player/Group03m/male_01.mdl",
	"models/player/Group03m/male_02.mdl",
	"models/player/Group03m/male_03.mdl",
	"models/player/Group03m/male_04.mdl",
	"models/player/Group03m/male_05.mdl",
	"models/player/Group03m/male_06.mdl",
	"models/player/Group03m/male_07.mdl",
	"models/player/Group03m/male_08.mdl",
	"models/player/Group03m/male_09.mdl",
	"models/player/Group03m/female_01.mdl",
	"models/player/Group03m/female_02.mdl",
	"models/player/Group03m/female_03.mdl",
	"models/player/Group03m/female_04.mdl",
	"models/player/Group03m/female_05.mdl",
	"models/player/Group03m/female_06.mdl",
	"models/player/monk.mdl",
	"models/player/mossman.mdl",
	"models/player/mossman_arctic.mdl",
	"models/player/odessa.mdl",
	"models/player/police.mdl",
	"models/player/police_fem.mdl",
	"models/player/Group02/male_02.mdl",
	"models/player/Group02/male_04.mdl",
	"models/player/Group02/male_06.mdl",
	"models/player/Group02/male_08.mdl",
	"models/player/skeleton.mdl",
	"models/player/soldier_stripped.mdl",
	"models/player/zombie_classic.mdl",
	"models/player/zombie_fast.mdl",
	"models/player/zombie_soldier.mdl",
};

std::vector<std::string> g_fallbacks;
std::unordered_set<std::string> g_allowed;

void AddEntry(std::string_view raw)
{
	std::string n = Normalize(raw);
	if (n.empty())
		return;
	if (g_allowed.insert(n).second)
		g_fallbacks.push_back(std::move(n));
}

bool LoadFile(const std::string& path)
{
	std::ifstream in(path);
	if (!in.is_open())
		return false;

	std::string line;
	while (std::getline(in, line))
	{
		std::size_t last_tab = line.find_last_of('\t');
		std::string_view path_field = (last_tab == std::string::npos)
			? std::string_view(line)
			: std::string_view(line).substr(last_tab + 1);
		AddEntry(path_field);
	}
	return true;
}

}

std::string Normalize(std::string_view raw)
{
	std::string out;
	out.reserve(raw.size());
	for (char c : raw)
	{
		if (c == '\r' || c == '\n' || c == '\t')
			continue;
		if (c == '\\')
			c = '/';
		else
			c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
		out.push_back(c);
	}
	while (!out.empty() && (out.back() == ' ' || out.back() == '/'))
		out.pop_back();
	std::size_t start = 0;
	while (start < out.size() && out[start] == ' ')
		++start;
	if (start > 0)
		out.erase(0, start);
	return out;
}

void Load(const std::string& override_path)
{
	g_allowed.clear();
	g_fallbacks.clear();

	bool loaded = false;
	if (!override_path.empty())
		loaded = LoadFile(override_path);

	if (!loaded || g_fallbacks.empty())
	{
		g_allowed.clear();
		g_fallbacks.clear();
		for (const char* p : kEmbedded)
			AddEntry(p);
	}
}

bool IsAllowed(std::string_view normalized_model_name)
{
	auto it = g_allowed.find(std::string(normalized_model_name));
	return it != g_allowed.end();
}

const std::vector<std::string>& Fallbacks()
{
	return g_fallbacks;
}

void SetFallbackPool(std::vector<std::string> pool)
{
	g_fallbacks = std::move(pool);
}

std::size_t Size()
{
	return g_fallbacks.size();
}

}
