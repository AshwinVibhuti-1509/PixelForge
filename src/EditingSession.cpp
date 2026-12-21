#include "EditingSession.hpp"
#include "Output.hpp"
#include <stdexcept>
#include <utility>
#include <type_traits>

EditingSession::EditingSession(Image image)
    : source(std::move(image)), current{source, {}, true} {
    if (source.getWidth() == 0) throw std::invalid_argument("Load an image before editing.");
}

void EditingSession::present(const Revision& revision, bool undo, const Prepare& prepare) {
    if (prepare) prepare(revision.image, revision.history, !revision.saved, undo);
}

void EditingSession::commit(Revision next) noexcept {
    static_assert(std::is_nothrow_move_constructible_v<Revision>);
    static_assert(std::is_nothrow_move_assignable_v<Revision>);
    static_assert(std::is_nothrow_move_assignable_v<std::optional<Revision>>);
    previous = std::move(current);
    current = std::move(next);
}

void EditingSession::apply(const Recipe& recipe, const Prepare& prepare) {
    if (!recipe.pipeline.size()) { present(current, canUndo(), prepare); return; }
    Revision next = current;
    recipe.pipeline.apply(next.image);
    next.history.insert(next.history.end(), recipe.steps.begin(), recipe.steps.end());
    next.saved = false;
    present(next, true, prepare);
    commit(std::move(next));
}

bool EditingSession::undo(const Prepare& prepare) {
    if (!previous) { present(current, false, prepare); return false; }
    present(*previous, false, prepare);
    current = std::move(*previous);
    previous.reset();
    return true;
}

bool EditingSession::reset(const Prepare& prepare) {
    if (current.history.empty()) { present(current, canUndo(), prepare); return false; }
    Revision next{source, {}, true};
    present(next, true, prepare);
    commit(std::move(next));
    return true;
}

std::filesystem::path EditingSession::saveAs(const std::filesystem::path& destination) {
    auto published = saveNew(destination, current.image);
    current.saved = true;
    return published;
}
