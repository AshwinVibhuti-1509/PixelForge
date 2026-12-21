#pragma once
#include "Image.hpp"
#include <exception>
#include <filesystem>
#include <functional>

// Publishes a completed image under a new name, or throws. Never replaces a file.
std::filesystem::path saveNew(const std::filesystem::path &target, const Image &image);
std::string extensionOf(const std::filesystem::path &path);
bool supportedImage(const std::filesystem::path &path);

// Formats filesystem paths as UTF-8 even when the native Windows locale is narrower.
std::string errorText(const std::exception& error);

// Internal data publication: writer must close and validate the staged file before returning.
// No destination replacement, even if another writer wins the race.
std::filesystem::path publishNewFile(const std::filesystem::path& target,
    const std::function<void(const std::filesystem::path&)>& writer);
