#pragma once

#include <cstddef>
#include <string>

namespace defaultplayers::model_hook
{

struct Stats
{
	std::size_t proxies_hooked      = 0;
	std::size_t fallbacks_precached = 0;
	std::size_t fallbacks_total     = 0;
	unsigned long long swaps        = 0;
	unsigned long long passthroughs = 0;
	int         first_index         = 0;
	std::string first_name;
	std::string status;
};

bool Install();

void Uninstall();

Stats Snapshot();

}
