#include "EditingSession.hpp"
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <chrono>
#include <fstream>

namespace fs = std::filesystem;
namespace {
int checks = 0;
void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
    ++checks;
}
struct Snapshot {
    int width, height;
    std::vector<int> rgb;
    std::vector<std::string> history;
    bool dirty, undo;
    bool operator==(const Snapshot& rhs) const {
        return width == rhs.width && height == rhs.height && rgb == rhs.rgb &&
               history == rhs.history && dirty == rhs.dirty && undo == rhs.undo;
    }
};
Snapshot snapshot(const Image& image, const std::vector<std::string>& history, bool dirty, bool undo) {
    Snapshot s{image.getWidth(), image.getHeight(), {}, history, dirty, undo};
    for (int y = 0; y < s.height; ++y)
        for (int x = 0; x < s.width; ++x) {
            const auto& p = image.getPixel(x,y);
            s.rgb.insert(s.rgb.end(), {p.getRed(), p.getGreen(), p.getBlue()});
        }
    return s;
}
Snapshot snapshot(const EditingSession& session) {
    return snapshot(session.image(), session.history(), session.dirty(), session.canUndo());
}
template<class F> void fails(F&& f) {
    bool threw = false;
    try { f(); } catch (const std::exception&) { threw = true; }
    check(threw, "Expected failure");
}
struct Temp {
    fs::path path = fs::temp_directory_path() / ("pf-transaction-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    Temp() { if (!fs::create_directory(path)) throw std::runtime_error("Cannot make temp directory"); }
    ~Temp() { std::error_code ec; fs::remove_all(path, ec); }
};
}
int main() {
    try {
        Image image(2, 3);
        image.setPixel(0,0,Pixel(12,34,56));
        EditingSession s(std::move(image));
        const auto initial = snapshot(s);
        Snapshot prepared = initial;
        auto observe = [&](const auto& candidate, const auto& history, bool dirty, bool undo) {
            prepared = snapshot(candidate,history,dirty,undo);
        };
        s.apply(makeRecipe({"invert"}), observe);
        check(snapshot(s) == prepared, "Apply presentation mismatch");
        const auto edited = snapshot(s);
        s.apply(makeRecipe({"rotate=90"}), observe);
        check(snapshot(s) == prepared && s.image().getWidth()==3, "Geometry presentation mismatch");
        const auto rotated = snapshot(s);
        auto failPrepare = [](const auto&, const auto&, bool, bool) { throw std::bad_alloc(); };
        fails([&]{s.apply(makeRecipe({"gray","crop=0,0,10,10"}),observe);});
        check(snapshot(s)==rotated, "Transform failure changed current");
        fails([&]{s.apply(makeRecipe({"document"}),failPrepare);});
        check(snapshot(s)==rotated, "Preset preparation changed current");
        fails([&]{s.undo(failPrepare);});
        check(snapshot(s)==rotated, "Failed undo changed current");
        fails([&]{s.reset(failPrepare);});
        check(snapshot(s)==rotated, "Failed reset changed current");
        check(s.undo(observe), "Undo lost after failures");
        auto expected = edited; expected.undo = false;
        check(snapshot(s)==expected && snapshot(s)==prepared, "Undo target lost after failures");
        check(!s.undo(observe) && snapshot(s)==prepared, "No-op undo presentation mismatch");
        check(s.reset(observe) && snapshot(s)==prepared, "Reset mismatch");
        auto reset = initial; reset.undo=true;
        check(snapshot(s)==reset, "Reset should restore clean original");
        check(!s.reset(observe) && snapshot(s)==prepared, "No-op reset consumed undo");
        check(s.undo(observe) && snapshot(s)==expected, "Reset undo mismatch");
        Temp temp;
        const auto path = temp.path / fs::u8path(u8"é-星.png");
        fails([&]{s.saveAs(temp.path/"missing"/"x.png");});
        check(snapshot(s)==expected, "Failed save changed state");
        check(s.saveAs(path)==fs::absolute(path), "Published path mismatch");
        check(fs::is_regular_file(path) && !s.dirty(), "Published file not marked saved");
        Image saved; std::string error;
        check(Image::loadImage(path,saved,error), "Cannot read published PNG");
        check(snapshot(saved,{},false,false).rgb==expected.rgb, "Published pixels mismatch");
        s.apply(makeRecipe({"gray"}));
        const auto dirty = snapshot(s);
        fails([&]{s.saveAs(path);});
        check(snapshot(s)==dirty, "Collision changed revision");
        check(Image::loadImage(path,saved,error) && snapshot(saved,{},false,false).rgb==expected.rgb,
              "Collision overwrote output");
        check(s.undo() && !s.dirty(), "Undo to saved revision failed");
        std::cout << checks << " transaction checks passed.\n";
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
