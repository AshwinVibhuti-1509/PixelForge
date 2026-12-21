#include "Batch.hpp"
#include "Output.hpp"
#include "BatchOutput.hpp"
#include <algorithm>
#include <chrono>
#include <ostream>
#include <stdexcept>

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

fs::path saveBatchImage(const fs::path &folder, const fs::path &source, const Image &image,
                        const std::string& extension) {
    const auto stem = source.stem();
    for (unsigned i = 1;; ++i) {
        const auto suffix = i == 1 ? std::string{} : "-" + std::to_string(i);
        try {
            auto name = stem;
            name += suffix + extension;
            return saveNew(folder / name, image);
        } catch (const fs::filesystem_error &e) {
            if (e.code() != std::errc::file_exists)
                throw;
        }
    }
}
BatchResult runBatch(const fs::path &input, const fs::path &output, const Recipe &recipe,
                     std::ostream &report) {
    if (!fs::is_directory(input))
        throw std::invalid_argument("Input folder does not exist: " + input.u8string());
    if (output.empty())
        throw std::invalid_argument("Choose an output folder.");
    fs::create_directories(output);
    if (fs::equivalent(input, output))
        throw std::invalid_argument("Choose separate input and output folders.");
    std::vector<fs::path> files;
    for (const auto &entry : fs::directory_iterator(input)) {
        if (entry.is_regular_file() && supportedImage(entry.path()))
            files.push_back(entry.path());
    }
    std::sort(files.begin(), files.end());
    if (files.empty())
        throw std::runtime_error("No supported images found in " + input.u8string());
    BatchResult result;
    for (std::size_t i = 0; i < files.size(); ++i) {
        const auto start = Clock::now();
        report << '[' << i + 1 << '/' << files.size() << "] " << files[i].filename().u8string()
               << " ... " << std::flush;
        try {
            Image image;
            std::string error;
            if (!Image::loadImage(files[i], image, error))
                throw std::runtime_error(error);
            recipe.pipeline.apply(image);
            auto dest = saveBatchImage(output, files[i], image, ".png");
            report << "saved " << dest.u8string();
            ++result.succeeded;
        } catch (const std::exception &e) {
            report << "failed: " << errorText(e);
            ++result.failed;
        }
        report << " (" << std::chrono::duration<double, std::milli>(Clock::now() - start).count()
               << " ms)\n";
    }
    report << result.succeeded << " succeeded, " << result.failed << " failed.\n";
    return result;
}
