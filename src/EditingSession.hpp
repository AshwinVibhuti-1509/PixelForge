#pragma once

#include "Recipe.hpp"
#include <filesystem>
#include <functional>
#include <optional>

// One original, one working revision and at most one undo revision.
class EditingSession {
public:
    explicit EditingSession(Image image);
    const Image& original() const { return source; }
    const Image& image() const { return current.image; }
    const std::vector<std::string>& history() const { return current.history; }
    bool dirty() const { return !current.saved; }
    bool canUndo() const { return previous.has_value(); }
    // Called synchronously before committing. The view is borrowed only for the call;
    // callbacks must not re-enter or mutate this session. Throwing leaves all revisions intact.
    using Prepare = std::function<void(const Image&, const std::vector<std::string>&,
                                       bool dirty, bool undo)>;
    void apply(const Recipe& recipe, const Prepare& prepare = {});
    bool undo(const Prepare& prepare = {});
    bool reset(const Prepare& prepare = {});
    std::filesystem::path saveAs(const std::filesystem::path& destination);
private:
    struct Revision {
        Image image;
        std::vector<std::string> history;
        bool saved;
    };
    Image source;
    Revision current;
    std::optional<Revision> previous;
    static void present(const Revision&, bool undo, const Prepare&);
    void commit(Revision next) noexcept;
};
