#pragma once
#include "Recipe.hpp"
#include <atomic>
#include <filesystem>
#include <functional>
#include <vector>

// A queued job publishes at most one new image. Cancellation is between files;
// a file already in progress can finish, including irreversible publication.
// Before any publication, each source must resolve to a regular file during a
// bounded metadata assessment. Ineligible entries cannot become eligible later.
// Cancellation observed during assessment or at a job boundary is latched for
// the rest of this queue. A pre-cancelled queue performs no filesystem work.
// This is not a filesystem snapshot: eligible paths are checked again and read
// live at execution; concurrent replacement/removal is not prevented.
// Duplicate sources are separate jobs. Invalid configuration throws before execution;
// a filesystem destination failure marks each attempted entry Failed.
enum class QueueState { Pending, Published, Failed, Cancelled };
struct QueueEntry {
    std::filesystem::path source, destination;
    QueueState state = QueueState::Pending;
    std::string error;
};
struct QueueReport {
    std::vector<QueueEntry> entries;
    std::size_t notificationFailures = 0;
};
using QueueProgress = std::function<void(const QueueEntry&, std::size_t completed, std::size_t total)>;
QueueReport processQueue(const std::vector<std::filesystem::path>& files,
                         const std::filesystem::path& output, const std::string& extension,
                         const Recipe& recipe, const std::atomic<bool>& cancel,
                         const QueueProgress& progress = {});
