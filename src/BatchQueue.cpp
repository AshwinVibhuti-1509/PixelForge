#include "BatchQueue.hpp"
#include "BatchOutput.hpp"
#include "Output.hpp"
#include <stdexcept>
#include <type_traits>

namespace fs = std::filesystem;
QueueReport processQueue(const std::vector<fs::path>& files, const fs::path& output,
                         const std::string& extension, const Recipe& recipe,
                         const std::atomic<bool>& cancel, const QueueProgress& progress) {
    if (files.empty() || files.size() > 10000) throw std::invalid_argument("Choose 1..10000 files.");
    if (output.empty() || !recipe.pipeline.size()) throw std::invalid_argument("Choose a destination and recipe.");
    if (extension != ".png" && extension != ".jpg" && extension != ".ppm")
        throw std::invalid_argument("Choose PNG, JPEG or PPM output.");
    QueueReport report;
    report.entries.reserve(files.size());
    for (const auto& source : files) report.entries.push_back({source, {}, QueueState::Pending, {}});
    // Freeze eligibility, not file contents, before any output can be published.
    // Only metadata is examined; duplicates and valid symbolic-link targets are
    // independent jobs. An initially absent source stays ineligible even if a
    // later publication creates that name (including through a directory alias).
    std::vector<bool> eligible(files.size(), false);
    bool cancelled = cancel.load();
    for (std::size_t i=0; i<files.size() && !cancelled; ++i) {
        if (cancel.load()) { cancelled = true; break; }
        std::error_code ec;
        eligible[i] = fs::is_regular_file(report.entries[i].source, ec) && !ec;
    }
    // Destination failures are per-entry failures rather than losing the whole report.
    // Check lazily so a pre-cancelled queue never touches the filesystem.
    bool destinationReady = false;
    static_assert(std::is_nothrow_move_assignable_v<fs::path>);
    for (std::size_t i=0; i<report.entries.size(); ++i) {
        auto& entry=report.entries[i];
        cancelled = cancelled || cancel.load();
        if (cancelled) entry.state=QueueState::Cancelled;
        else {
            try {
                if (!eligible[i])
                    throw std::runtime_error("Input was not an accessible regular file at initial queue assessment.");
                // Recheck the live path before decoding. External changes are not
                // frozen: a replacement regular file may be read, and a removed
                // or non-regular file fails. This is not an atomic filesystem snapshot.
                std::error_code ec;
                if (!fs::is_regular_file(entry.source, ec) || ec)
                    throw std::runtime_error("Initially eligible input is no longer an accessible regular file.");
                if (!destinationReady) {
                    fs::create_directories(output);
                    if (!fs::is_directory(output))
                        throw std::runtime_error("Output destination is not a directory.");
                    destinationReady = true;
                }
                Image image;
                std::string error;
                if (!Image::loadImage(entry.source,image,error)) throw std::runtime_error(error);
                recipe.pipeline.apply(image);
                entry.destination=saveBatchImage(output,entry.source,image,extension);
                entry.state=QueueState::Published;
            } catch (const std::exception& e) {
                entry.state=QueueState::Failed;
                try { entry.error=errorText(e); } catch (...) { /* state remains accurate */ }
            }
        }
        // Observer errors do not reclassify a successful file publication.
        if (progress) try {progress(entry,i+1,report.entries.size());}
        catch (...) {++report.notificationFailures;}
    }
    return report;
}
