#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace defaultplayers::allowlist
{

void Load(const std::string& override_path);

bool IsAllowed(std::string_view normalized_model_name);

std::string Normalize(std::string_view raw);

const std::vector<std::string>& Fallbacks();

void SetFallbackPool(std::vector<std::string> pool);

std::size_t Size();

}
