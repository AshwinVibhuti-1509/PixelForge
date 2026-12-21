#pragma once
#include "Image.hpp"
#include <filesystem>
// Used by both directory batch and explicit file queue.
std::filesystem::path saveBatchImage(const std::filesystem::path& folder,
    const std::filesystem::path& source, const Image& image, const std::string& extension);
