#include "EditingSession.hpp"
#include <iostream>
#include <stdexcept>

namespace {
int checks = 0;
void check(bool state, const char* message) {
    if (!state) throw std::runtime_error(message);
    ++checks;
}
}

int main() {
    try {
        Image input(1, 1);
        input.setPixel(0, 0, Pixel(12, 34, 56));
        EditingSession editor(std::move(input));
        check(!editor.dirty() && !editor.canUndo(), "Loaded revision must be clean");
        editor.apply(makeRecipe({"invert"}));
        check(editor.dirty() && editor.image().getPixel(0,0).getRed() == 243, "Edit must be dirty");
        check(editor.original().getPixel(0,0).getRed() == 12, "Original changed");
        try {
            editor.apply(makeRecipe({"gray","crop=0,0,2,2"}));
            throw std::runtime_error("Invalid candidate succeeded");
        } catch (const std::invalid_argument&) {}
        check(editor.history() == std::vector<std::string>{"invert"}, "Failed edit changed history");
        check(editor.image().getPixel(0,0).getRed() == 243 && editor.canUndo(), "Failed edit changed revision");
        check(editor.reset() && !editor.dirty(), "Reset must restore the persisted original");
        check(!editor.reset() && editor.canUndo(), "Second reset consumed undo");
        check(editor.undo() && editor.dirty(), "Undo reset must restore unsaved revision");
        check(!editor.undo(), "Only one undo revision is retained");
        std::cout << checks << " session checks passed.\n";
        return 0;
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
