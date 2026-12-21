#include "Image.hpp"
#include "Output.hpp"
#include "ImageEncoding.hpp"
#include "../third_party/stb/stb_image.h"
#include "../third_party/stb/stb_image_write.h"
#include <charconv>
#include <cstdio>
#include <cctype>
#include <fstream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <utility>

namespace {
struct FileCloser {
    void operator()(std::FILE* file) const noexcept { std::fclose(file); }
};

std::size_t pixelCount(int width, int height) {
    if (width < 1 || height < 1 || width > Image::maxSide || height > Image::maxSide ||
        static_cast<long long>(width) * height > Image::maxPixels)
        throw std::invalid_argument(
            "Dimensions must be positive, at most 32768 per side and 24 million pixels.");
    return static_cast<std::size_t>(width) * height;
}

// Read one bounded ASCII token at a time, including comments between channels.
std::string token(std::istream &input) {
    std::string result;
    for (;;) {
        const int c = input.peek();
        if (c == std::char_traits<char>::eof())
            break;
        if (c == '#' || std::isspace(static_cast<unsigned char>(c))) {
            if (!result.empty())
                break;
            if (c == '#')
                input.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            else
                input.get();
        } else {
            if (result.size() >= 16)
                throw std::runtime_error("P3 token is too long.");
            result.push_back(static_cast<char>(input.get()));
        }
    }
    return result;
}
int number(std::istream &input) {
    const auto s = token(input);
    int n = 0;
    const auto end = s.data() + s.size();
    const char* first = s.data();
    if (!s.empty() && s.front() == '+') ++first;
    if (first != s.data() && first != end && *first == '-') throw std::runtime_error("Invalid P3 integer.");
    auto parsed = std::from_chars(first, end, n);
    if (parsed.ec != std::errc{} || parsed.ptr != end)
        throw std::runtime_error("Expected a P3 integer. Check the header and pixel count.");
    return n;
}
int channel(std::istream &input) {
    int n = number(input);
    if (n < 0 || n > 255)
        throw std::runtime_error("P3 channel outside 0..255.");
    return n;
}
} // namespace

Image::Image() : width(0), height(0) {}
Image::Image(int w, int h) : width(w), height(h), pixels(pixelCount(w, h)) {}
Image::Image(Image&& other) noexcept
    : width(std::exchange(other.width, 0)), height(std::exchange(other.height, 0)),
      pixels(std::move(other.pixels)) {}

Image& Image::operator=(Image other) noexcept {
    // Construct the replacement before changing any dimension or owned storage.
    std::swap(width, other.width);
    std::swap(height, other.height);
    pixels.swap(other.pixels);
    return *this;
}
int Image::getWidth() const { return width; }
int Image::getHeight() const { return height; }
std::size_t Image::index(int x, int y) const {
    if (x < 0 || x >= width || y < 0 || y >= height)
        throw std::out_of_range("Pixel coordinates are outside the image");
    return static_cast<std::size_t>(y) * width + x;
}
Pixel &Image::getPixel(int x, int y) { return pixels[index(x, y)]; }
const Pixel &Image::getPixel(int x, int y) const { return pixels[index(x, y)]; }
void Image::setPixel(int x, int y, const Pixel &pixel) { getPixel(x, y) = pixel; }

bool Image::loadP3(const std::filesystem::path &filename, Image &image, std::string &error) {
    try {
        std::ifstream input(filename);
        if (!input)
            throw std::runtime_error("Cannot open input: " + filename.u8string());
        if (token(input) != "P3")
            throw std::runtime_error("Expected a plain-text P3 PPM.");
        int w = number(input);
        int h = number(input);
        if (number(input) != 255)
            throw std::runtime_error("P3 maximum must be 255.");
        Image loaded(w, h);
        for (auto &p : loaded.pixels) {
            int r = channel(input);
            int g = channel(input);
            p = Pixel(r, g, channel(input));
        }
        if (!token(input).empty() || input.bad())
            throw std::runtime_error("Extra P3 data or input read error.");
        image = std::move(loaded);
        error.clear();
        return true;
    } catch (const std::exception &e) {
        error = errorText(e);
        return false;
    }
}

static bool encodeP3(const std::filesystem::path &filename, const Image &image,
                     std::string &error) {
    std::ofstream out(filename);
    out << "P3\n" << image.getWidth() << ' ' << image.getHeight() << "\n255\n";
    for (int y = 0; y < image.getHeight(); ++y) {
        for (int x = 0; x < image.getWidth(); ++x) {
            const Pixel &p = image.getPixel(x, y);
            out << p.getRed() << ' ' << p.getGreen() << ' ' << p.getBlue() << '\n';
        }
    }
    out.close();
    if (!out) {
        error = "Failed to write P3 output: " + filename.u8string();
        return false;
    }
    error.clear();
    return true;
}

bool Image::loadImage(const std::filesystem::path &filename, Image &image, std::string &error) {
    if (extensionOf(filename) == ".ppm")
        return loadP3(filename, image, error);
    if (!supportedImage(filename)) {
        error = "Choose a PPM, PNG, JPG or JPEG image.";
        return false;
    }
    try {
        // Inspect and decode through the same open file.
#if defined(_MSC_VER)
        std::FILE* handle = nullptr;
        _wfopen_s(&handle, filename.c_str(), L"rb");
#elif defined(_WIN32)
        std::FILE* handle = _wfopen(filename.c_str(), L"rb");
#else
        std::FILE* handle = std::fopen(filename.c_str(), "rb");
#endif
        std::unique_ptr<std::FILE, FileCloser> file(handle);
        if (!file)
            throw std::runtime_error("Cannot open input: " + filename.u8string());
        int w = 0, h = 0, channels = 0;
        if (!stbi_info_from_file(file.get(), &w, &h, &channels))
            throw std::runtime_error("Unrecognized or damaged image: " + filename.u8string());
        pixelCount(w, h);
        std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> bytes(
            stbi_load_from_file(file.get(), &w, &h, &channels, 3), &stbi_image_free);
        if (!bytes)
            throw std::runtime_error("Cannot decode image: " + filename.u8string());
        Image loaded(w, h);
        auto *rgb = bytes.get();
        for (auto &p : loaded.pixels) {
            p = Pixel(rgb[0], rgb[1], rgb[2]);
            rgb += 3;
        }
        image = std::move(loaded);
        error.clear();
        return true;
    } catch (const std::exception &e) {
        error = errorText(e);
        return false;
    }
}

bool encodeImage(const std::filesystem::path &filename, const Image &image, ImageFormat format,
                 std::string &error) {
    if (format == ImageFormat::P3)
        return encodeP3(filename, image, error);
    const int w = image.getWidth(), h = image.getHeight();
    try {
        std::vector<unsigned char> data(pixelCount(w, h) * 3);
        auto it = data.begin();
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                const auto &p = image.getPixel(x, y);
                *it++ = static_cast<unsigned char>(p.getRed());
                *it++ = static_cast<unsigned char>(p.getGreen());
                *it++ = static_cast<unsigned char>(p.getBlue());
            }
        }
        std::ofstream out(filename, std::ios::binary);
        if (!out)
            throw std::runtime_error("Cannot open output: " + filename.u8string());
        auto write = [](void *context, void *bytes, int size) {
            static_cast<std::ostream *>(context)->write(static_cast<const char *>(bytes), size);
        };
        const int ok = format == ImageFormat::JPEG
                           ? stbi_write_jpg_to_func(write, static_cast<std::ostream *>(&out), w, h,
                                                    3, data.data(), 90)
                           : stbi_write_png_to_func(write, static_cast<std::ostream *>(&out), w, h,
                                                    3, data.data(), w * 3);
        out.close();
        if (!ok || !out)
            throw std::runtime_error("Failed to finish writing: " + filename.u8string());
        error.clear();
        return true;
    } catch (const std::exception &e) {
        error = errorText(e);
        return false;
    }
}
static bool saveAs(const std::filesystem::path &filename, const Image &image, ImageFormat format,
                   std::string &error) {
    try {
        publishImage(filename, image, format);
        error.clear();
        return true;
    } catch (const std::exception &e) {
        error = errorText(e);
        return false;
    }
}
bool Image::saveP3(const std::filesystem::path &f, const Image &image, std::string &e) {
    return saveAs(f, image, ImageFormat::P3, e);
}
bool Image::savePng(const std::filesystem::path &f, const Image &image, std::string &e) {
    return saveAs(f, image, ImageFormat::PNG, e);
}
bool Image::saveJpeg(const std::filesystem::path &f, const Image &image, std::string &e) {
    return saveAs(f, image, ImageFormat::JPEG, e);
}
