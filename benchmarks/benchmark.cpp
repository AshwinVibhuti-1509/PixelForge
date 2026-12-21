#include "Recipe.hpp"
#include "ConsoleIO.hpp"
#include "Output.hpp"
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <utility>

namespace {
using Clock = std::chrono::steady_clock;
namespace fs = std::filesystem;
using Samples = std::vector<double>;

double median(Samples times) {
    std::sort(times.begin(), times.end());
    return times.at(times.size()/2);
}
double milliseconds(Clock::time_point start, Clock::time_point end) {
    return std::chrono::duration<double,std::milli>(end-start).count();
}
Image pattern(int w, int h) {
    Image source(w,h);
    for (int y=0; y<h; ++y)
        for (int x=0; x<w; ++x)
            source.setPixel(x,y,Pixel(x%256,y%256,(x+y)%256));
    return source;
}
void processing(const Image& source) {
    for (const std::string word : {"gray","blur=3","sharpen","thumbnail"}) {
        auto recipe = makeRecipe({word});
        Samples times;
        for (int run=0; run<6; ++run) {
            auto image = source;
            auto start = Clock::now();
            recipe.pipeline.apply(image);
            auto end = Clock::now();
            if (run) times.push_back(milliseconds(start,end));
        }
        int w=source.getWidth(), h=source.getHeight();
        std::cout << w << ',' << h << ',' << w*h << ',' << word << ',' << median(times) << '\n';
    }
}
void pngStages(const Image& source, const fs::path& folder) {
    const auto input = saveNew(folder/"source.png",source);
    auto recipe = makeRecipe({"gray"});
    Samples decode, process, encode;
    for (int run=0; run<6; ++run) {
        Image image;
        std::string error;
        auto start = Clock::now();
        if (!Image::loadImage(input,image,error)) throw std::runtime_error(error);
        auto decoded = Clock::now();
        recipe.pipeline.apply(image);
        auto processed = Clock::now();
        const auto saved = saveNew(folder/"result.png",image);
        auto end = Clock::now();
        if (run) {
            decode.push_back(milliseconds(start,decoded));
            process.push_back(milliseconds(decoded,processed));
            encode.push_back(milliseconds(processed,end));
        }
        fs::remove(saved);
    }
    fs::remove(input);
    int w=source.getWidth(), h=source.getHeight();
    std::cout << w << ',' << h << ',' << w*h << ",gray," << median(decode) << ','
              << median(process) << ',' << median(encode) << '\n';
}
}

#ifdef _WIN32
int wmain(int argc, wchar_t** nativeArgs) {
#else
int main(int argc, char** nativeArgs) {
#endif
    ConsoleOutput console;
    try {
        const auto argv = arguments(argc, nativeArgs);
        bool io = argc == 3 && std::string(argv[1]) == "--io";
        if (argc != 1 && !io) throw std::invalid_argument("Usage: pixelforge_bench [--io NEW_DIRECTORY]");
        std::filesystem::path folder;
        if (io) {
            folder=fs::u8path(argv[2]);
            if (!std::filesystem::create_directory(folder)) throw std::runtime_error("Choose a new benchmark folder.");
        }
        std::cout << std::fixed << std::setprecision(3) << "width,height,pixels,filter,"
                  << (io ? "decode_ms,process_ms,encode_publish_ms\n" : "median_ms\n");
        for (auto size : {std::pair<int,int>{256,192},{1024,768},{1920,1080}}) {
            auto source=pattern(size.first,size.second);
            if (io) pngStages(source,folder);
            else processing(source);
        }
        if (io) std::filesystem::remove(folder);
        return 0;
    } catch (const std::exception& e) {
        std::cerr << errorText(e) << '\n';
        return 1;
    }
}
