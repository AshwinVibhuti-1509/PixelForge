#pragma once
#include "Image.hpp"
#include <filesystem>

// Internal I/O boundary. Only publishImage chooses the fresh staging path for encodeImage.
enum class ImageFormat { P3, PNG, JPEG };
std::filesystem::path publishImage(const std::filesystem::path &target, const Image &image,
                                   ImageFormat format);
bool encodeImage(const std::filesystem::path &stagingFile, const Image &image, ImageFormat format,
                 std::string &error);
