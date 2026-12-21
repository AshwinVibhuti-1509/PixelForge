#include "BatchQueue.hpp"
#include "Output.hpp"
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>
namespace fs = std::filesystem;
namespace {
unsigned checks = 0;
void require(bool ok, const char* what) {
    if (!ok) throw std::runtime_error(what);
    ++checks;
}
void put(const fs::path& path, const char* data) {
    std::ofstream stream(path, std::ios::binary);
    stream << data;
    stream.close();
    if (!stream) throw std::runtime_error("Fixture write failed");
}
std::string bytes(const fs::path& path) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream) throw std::runtime_error("Fixture read failed");
    return {std::istreambuf_iterator<char>(stream), {}};
}
bool pixel(const fs::path& path, int r, int g, int b) {
    Image image; std::string error;
    if (!Image::loadImage(path, image, error)) throw std::runtime_error(error);
    const auto p = image.getPixel(0, 0);
    return p.getRed() == r && p.getGreen() == g && p.getBlue() == b;
}
constexpr auto original = "P3\n1 1\n255\n10 20 30\n";
constexpr auto replacement = "P3\n1 1\n255\n1 2 3\n";
void run(const fs::path& root) {
    const auto source = root / "source", out = root / "exports";
    fs::create_directories(source); fs::create_directories(out);
    const auto input = source / "same.ppm", generated = out / "same.ppm";
    put(input, original);
    std::atomic<bool> cancel{false}; const auto recipe = makeRecipe({"invert"});
    auto report = processQueue({input, generated}, out, ".ppm", recipe, cancel);
    require(report.entries.size() == 2, "Exact reproduction entry count");
    require(report.entries[0].state == QueueState::Published && report.entries[0].destination == generated, "First job publication");
    require(report.entries[1].state == QueueState::Failed && report.entries[1].destination.empty(), "Initially missing generated source rejected");
    require(report.entries[1].error.find("initial queue assessment") != std::string::npos, "Initial failure explained");
    require(pixel(generated, 245, 235, 225), "Output RGB correct");
    require(!fs::exists(out / "same-2.ppm"), "No self-generated second output");
    require(bytes(input) == original, "Source unchanged");
    // Lexical path aliases and repeated missing paths must not change eligibility.
    auto alias = root / "alias";
    auto aliasReport = processQueue({input, alias / "." / "same.ppm", alias / "same.ppm"}, alias, ".ppm", recipe, cancel);
    require(aliasReport.entries[0].state == QueueState::Published, "Alias test first publish");
    require(aliasReport.entries[1].state == QueueState::Failed && aliasReport.entries[2].state == QueueState::Failed, "Aliased missing sources rejected");
    require(!fs::exists(alias / "same-2.ppm"), "Alias test no extra output");
    // An existing output-file path is a legitimate input if it existed initially.
    auto dup = processQueue({input, generated, input}, out, ".ppm", recipe, cancel);
    for (const auto& e : dup.entries) require(e.state == QueueState::Published, "Initially valid duplicate or alias accepted");
    require(pixel(dup.entries[0].destination,245,235,225) && pixel(dup.entries[1].destination,10,20,30) && pixel(dup.entries[2].destination,245,235,225), "Valid duplicates use their own source");
    require(dup.entries[0].destination != dup.entries[1].destination && dup.entries[1].destination != dup.entries[2].destination && dup.entries[0].destination != dup.entries[2].destination, "Collision outputs distinct");
    require(pixel(generated,245,235,225) && bytes(input)==original, "Existing source and output protected");
    // Mutations from an observer occur after the assessment. No file snapshot is promised.
    const auto late = source / "late.ppm", removed = source / "removed.ppm", changed = source / fs::u8path(u8"réplaced-色.ppm"), nonregular = source / "folder.ppm";
    put(removed, original); put(changed, original); fs::create_directory(nonregular);
    auto live = processQueue({input, late, removed, changed, nonregular}, root/"live", ".ppm", recipe, cancel,
        [&](const QueueEntry&, std::size_t n, std::size_t) { if (n==1) { put(late, original); fs::remove(removed); put(changed, replacement); } });
    require(live.notificationFailures == 0, "Observer mutations completed");
    require(live.entries[0].state == QueueState::Published, "Live fixture first publication");
    require(live.entries[1].state == QueueState::Failed && live.entries[1].error.find("initial queue assessment") != std::string::npos, "Externally created late file still ineligible");
    require(live.entries[2].state == QueueState::Failed && live.entries[2].error.find("no longer") != std::string::npos, "Removed eligible source fails honestly");
    require(live.entries[3].state == QueueState::Published && pixel(live.entries[3].destination,254,253,252), "Eligible replacement read live with Unicode filename");
    require(live.entries[4].state == QueueState::Failed, "Directory rejected as input");
    auto invalid = processQueue({root/"absent.ppm", nonregular},root/"unused", ".ppm",recipe,cancel);
    require(invalid.entries[0].state == QueueState::Failed && invalid.entries[1].state == QueueState::Failed && !fs::exists(root/"unused"), "No destination created for entirely ineligible queue");
    // Cancellation outranks eligibility, including a missing source. Observer exceptions
    // and attempted cancellation resets cannot change already published results.
    cancel = true; std::size_t callbacks=0;
    auto pre = processQueue({input, root/"absent.ppm"},root/"pre", ".ppm",recipe,cancel,
        [&](const QueueEntry&,std::size_t,std::size_t){++callbacks;cancel=false;});
    require(pre.entries[0].state==QueueState::Cancelled && pre.entries[1].state==QueueState::Cancelled && callbacks==2 && !fs::exists(root/"pre"), "Pre-cancel latched; no destination");
    cancel=false; callbacks=0;
    auto stop=processQueue({input,root/"absent.ppm",input},root/"stop",".ppm",recipe,cancel,
        [&](const QueueEntry&,std::size_t n,std::size_t){++callbacks;cancel=(n==1);throw std::runtime_error("observer failure");});
    require(stop.entries[0].state==QueueState::Published && pixel(stop.entries[0].destination,245,235,225), "Published output remains successful");
    require(stop.entries[1].state==QueueState::Cancelled && stop.entries[2].state==QueueState::Cancelled && stop.notificationFailures==3 && callbacks==3, "Cancelled statuses and observer failures accurate");
    bool stagingLeak = false;
    for (const auto& f : fs::recursive_directory_iterator(root))
        if (f.path().filename().u8string().find(".pixelforge-tmp-") == 0) stagingLeak = true;
    require(!stagingLeak, "No staging leaks");
}
}
int main() {
    try {
        const auto root=fs::temp_directory_path()/("pf-r2-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        if (!fs::create_directory(root)) throw std::runtime_error("Temp collision");
        struct Cleanup { fs::path path; ~Cleanup(){ std::error_code ec; fs::remove_all(path,ec); } } cleanup{root};
        run(root);
        std::cout << "Forge R2 PF-055 checks: " << checks << " passed.\n";
        return 0;
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
