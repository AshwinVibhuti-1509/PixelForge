#ifndef PIXELFORGE_IMAGE_HPP
#define PIXELFORGE_IMAGE_HPP

#include "Pixel.hpp"

#include <filesystem>
#include <string>
#include <vector>

class Image {
public:
    static constexpr int maxSide = 32768;
    static constexpr int maxPixels = 24000000;
    Image();
    Image(int width, int height);
    Image(const Image&) = default;
    Image(Image&& other) noexcept;
    Image& operator=(Image other) noexcept;

    int getWidth() const;
    int getHeight() const;

    Pixel &getPixel(int x, int y);
    const Pixel &getPixel(int x, int y) const;
    void setPixel(int x, int y, const Pixel &pixel);

    static bool loadP3(const std::filesystem::path &filename, Image &image, std::string &error);
    static bool saveP3(const std::filesystem::path &filename, const Image &image, std::string &error);
    static bool loadImage(const std::filesystem::path &filename, Image &image, std::string &error);
    static bool savePng(const std::filesystem::path &filename, const Image &image, std::string &error);
    static bool saveJpeg(const std::filesystem::path &filename, const Image &image, std::string &error);

private:
    std::size_t index(int x, int y) const;
    int width;
    int height;
    std::vector<Pixel> pixels;
};

#endif
