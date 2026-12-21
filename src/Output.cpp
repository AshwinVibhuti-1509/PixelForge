#include "Output.hpp"
#include "ImageEncoding.hpp"
#include <algorithm>
#include <cctype>
#include <stdexcept>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace fs = std::filesystem;
std::string errorText(const std::exception& error) {
    const auto* fsError = dynamic_cast<const fs::filesystem_error*>(&error);
    if (!fsError) return error.what();
    std::string message = fsError->code() == std::errc::file_exists
        ? "Choose a new output filename" : "Filesystem error " + std::to_string(fsError->code().value());
    if (!fsError->path1().empty()) message += ": " + fsError->path1().u8string();
    if (!fsError->path2().empty()) message += " -> " + fsError->path2().u8string();
    return message;
}
std::string extensionOf(const fs::path &path) {
    auto ext = path.extension().u8string();
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return ext;
}
bool supportedImage(const fs::path &path) {
    const auto ext = extensionOf(path);
    return ext == ".ppm" || ext == ".png" || ext == ".jpg" || ext == ".jpeg";
}

namespace {
struct StagingDirectory {
    fs::path path, data;
    explicit StagingDirectory(const fs::path &parent) {
        for (unsigned i = 0;; ++i) {
            path = parent / (".pixelforge-tmp-" + std::to_string(i));
            std::error_code ec;
            data = path / "data";
            if (fs::create_directory(path, ec))
                return;
            if (ec && ec != std::errc::file_exists)
                throw fs::filesystem_error("Cannot create staging directory", path, ec);
        }
    }
    ~StagingDirectory() {
        std::error_code ignored;
        fs::remove(data, ignored);
        fs::remove(path, ignored);
    }
};
} // namespace

fs::path saveNew(const fs::path &target, const Image &image) {
    if (!supportedImage(target))
        throw std::invalid_argument("Choose a .ppm, .png, .jpg or .jpeg filename.");
    const auto ext = extensionOf(target);
    const auto format = ext == ".ppm"   ? ImageFormat::P3
                        : ext == ".png" ? ImageFormat::PNG
                                        : ImageFormat::JPEG;
    return publishImage(target, image, format);
}

fs::path publishNewFile(const fs::path& target,
                        const std::function<void(const fs::path&)>& writer) {
    auto dest = fs::absolute(target);
    if (fs::exists(fs::symlink_status(dest)))
        throw fs::filesystem_error("Choose a new output filename", dest,
                                   std::make_error_code(std::errc::file_exists));
    if (!fs::is_directory(dest.parent_path()))
        throw std::runtime_error("Output folder does not exist: " + dest.parent_path().u8string());
    StagingDirectory stage(dest.parent_path());
    const auto& temp = stage.data;
    writer(temp);
    if (!fs::is_regular_file(temp) || fs::file_size(temp) == 0)
        throw std::runtime_error("Writer produced an empty file.");
#ifdef _WIN32
    // Same-volume rename; flags 0 forbid replacement even if another writer won the race.
    if (!MoveFileExW(temp.c_str(), dest.c_str(), 0)) {
        const auto code = GetLastError();
        throw fs::filesystem_error("Cannot publish output", dest,
                                   std::error_code(code, std::system_category()));
    }
#else
    fs::create_hard_link(temp, dest);
#endif
    // Non-const local: implicit move/NRVO cannot allocate after publication.
    return dest;
}

fs::path publishImage(const fs::path &target, const Image &image, ImageFormat format) {
    if (image.getWidth() == 0)
        throw std::invalid_argument("Load an image before saving.");
    return publishNewFile(target, [&](const fs::path& temp) {
        std::string error;
        if (!encodeImage(temp, image, format, error))
            throw std::runtime_error(error);
    });
}
