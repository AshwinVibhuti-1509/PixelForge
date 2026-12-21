#include "Batch.hpp"
#include "BatchQueue.hpp"
#include "RecipeDocument.hpp"
#include "PixelAnalysis.hpp"
#include <fstream>
#include <charconv>
#include "ConsoleIO.hpp"
#include "EditingSession.hpp"
#include "Version.hpp"
#include "Output.hpp"
#include <chrono>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace fs = std::filesystem;
namespace {
struct EndOfInput { bool unsaved = false; };
struct Cancelled {};
std::string prompt(const char *label) {
    std::cout << label << std::flush;
    std::string line;
    if (!readConsoleLine(line))
        throw EndOfInput{};
    const auto start = line.find_first_not_of(" \t\r");
    if (start == std::string::npos)
        return {};
    return line.substr(start, line.find_last_not_of(" \t\r") - start + 1);
}
fs::path askPath(const char *label) {
    auto line = prompt(label);
    if (line.empty()) throw Cancelled{};
    if (line.size() >= 2 && line.front() == '"' && line.back() == '"')
        line = line.substr(1, line.size() - 2);
    if (line.empty())
        throw std::invalid_argument("Enter a file or folder path.");
    return fs::u8path(line);
}
Image readImage(const fs::path &path) {
    Image image;
    std::string error;
    if (!Image::loadImage(path, image, error))
        throw std::runtime_error(error);
    return image;
}
Recipe chooseRecipe() {
    std::cout << "\n1  Black and White       2  Document Enhancement\n"
                 "3  Thumbnail Preparation 4  Vintage\n5  Custom filter pipeline\n";
    auto choice = prompt("Preset or pipeline number [1-5, Enter to cancel]> ");
    if (choice.empty()) throw Cancelled{};
    if (choice == "1")
        return makeRecipe({"bw"});
    if (choice == "2")
        return makeRecipe({"document"});
    if (choice == "3")
        return makeRecipe({"thumbnail"});
    if (choice == "4")
        return makeRecipe({"vintage"});
    if (choice != "5")
        throw std::invalid_argument("Choose a number from 1 to 5.");
    std::cout << recipeHelp();
    auto filters = prompt("Filters in order [Enter to cancel]> ");
    if (filters.empty()) throw Cancelled{};
    std::istringstream line(filters);
    std::vector<std::string> words;
    for (std::string word; line >> word;)
        words.push_back(word);
    return makeRecipe(words);
}
void printStatus(const EditingSession& session) {
    std::cout << session.image().getWidth() << 'x' << session.image().getHeight();
    if (session.history().empty()) std::cout << " | Original";
    else {
        std::cout << " | History:";
        for (const auto& step : session.history()) std::cout << ' ' << step;
    }
    if (session.dirty()) std::cout << " | Unsaved changes";
    std::cout << '\n';
}

void saveSession(EditingSession& session) {
    const auto dest = session.saveAs(askPath("New output file (.ppm/.png/.jpg, Enter to cancel)> "));
    std::cout << "Saved " << dest.u8string() << '\n';
}

bool closeSession(EditingSession& session) {
    if (!session.dirty()) return true;
    for (;;) {
        auto answer = prompt("Unsaved changes: 1 Save as and close   2 Discard   3 Cancel> ");
        if (answer == "1") { saveSession(session); return true; }
        if (answer == "2") return true;
        if (answer.empty() || answer == "3") return false;
        std::cout << "Choose 1, 2 or 3.\n";
    }
}

void edit(const fs::path &source) {
    EditingSession session(readImage(source));
    std::cout << "Loaded " << fs::absolute(source).u8string() << '\n';
    for (;;) {
        printStatus(session);
        std::cout << "1 Apply filters   2 Undo   3 Reset   4 Save as   5 Back (close image)\n";
        try {
            auto choice = prompt("Edit menu [1-5]> ");
            if (choice == "1") {
                auto recipe = chooseRecipe();
                auto start = std::chrono::steady_clock::now();
                session.apply(recipe);
                auto ms = std::chrono::duration<double, std::milli>(
                              std::chrono::steady_clock::now() - start)
                              .count();
                std::cout << "Applied " << recipe.steps.size() << " step(s) in " << ms << " ms.\n";
            } else if (choice == "2") {
                if (!session.undo()) std::cout << "Nothing to undo.\n";
            } else if (choice == "3") {
                if (!session.reset()) std::cout << "Already at the original image.\n";
            } else if (choice == "4") {
                saveSession(session);
            } else if (choice == "5") {
                if (closeSession(session)) return;
            } else
                std::cout << "Choose an edit menu number from 1 to 5.\n";
        } catch (const EndOfInput&) {
            throw EndOfInput{session.dirty()};
        } catch (const Cancelled&) {
            std::cout << "Cancelled.\n";
        } catch (const std::exception &e) {
            std::cout << "Error: " << errorText(e) << '\n';
        }
    }
}
void interactive() {
    std::cout << "PixelForge | Offline image toolkit\nRelative paths start in "
              << fs::current_path().u8string() << '\n';
    for (;;) {
        std::cout << "\n1 Edit an image   2 Process a folder   3 Exit\n";
        auto choice = prompt("Main menu [1-3]> ");
        try {
            if (choice == "1")
                edit(askPath("Input image path (.ppm/.png/.jpg, Enter to cancel)> "));
            else if (choice == "2") {
                auto input = askPath("Input folder path [Enter to cancel]> ");
                auto output = askPath("Separate output folder path [Enter to cancel]> ");
                runBatch(input, output, chooseRecipe(), std::cout);
            } else if (choice == "3")
                return;
            else
                std::cout << "Choose a main menu number from 1 to 3.\n";
        } catch (const Cancelled&) {
            std::cout << "Cancelled.\n";
        } catch (const std::exception &e) {
            std::cout << "Error: " << errorText(e) << '\n';
        }
    }
}
int coordinate(const std::string& value) {
    int result=0;
    auto parsed=std::from_chars(value.data(),value.data()+value.size(),result);
    if (parsed.ec!=std::errc{} || parsed.ptr!=value.data()+value.size())
        throw std::invalid_argument("Invalid pixel coordinate.");
    return result;
}
Recipe readRecipeFile(const fs::path& path) {
    return loadRecipeDocument(path).compile();
}
void printPixel(const Pixel& p) {
    std::cout << p.getRed() << ',' << p.getGreen() << ',' << p.getBlue();
}
void help() {
    std::cout << "PixelForge\n  pixelforge                         Interactive editor\n"
                 "  pixelforge edit INPUT OUTPUT FILTER...\n  pixelforge batch INPUT_DIR "
                 "OUTPUT_DIR FILTER...\n\n"
              << "  pixelforge recipe-save OUTPUT_RECIPE FILTER...\n"
                 "  pixelforge recipe-edit INPUT OUTPUT RECIPE_FILE\n"
                 "  pixelforge recipe-batch INPUT_DIR OUTPUT_DIR RECIPE_FILE\n"
                 "  pixelforge inspect INPUT X Y [sharpen|edges]\n"
                 "  pixelforge queue OUTPUT_DIR png|jpg|ppm RECIPE_FILE INPUT...\n"
              << recipeHelp();
}
} // namespace
#ifdef _WIN32
int wmain(int argc, wchar_t** nativeArgs) {
#else
int main(int argc, char** nativeArgs) {
#endif
    ConsoleOutput console;
    try {
        auto argv = arguments(argc, nativeArgs);
        if (argc == 1) {
            interactive();
            return 0;
        }
        std::string command(argv[1]);
        if (command == "--version") { std::cout << pixelForgeVersion << '\n'; return 0; }
        if (command == "--help" || command == "-h") {
            help();
            return 0;
        }
        if (command=="recipe-save" && argc>=4) {
            RecipeDocument document;
            for (int i=3;i<argc;++i) document.steps.push_back({true,argv[i]});
            const auto path=saveRecipeDocument(fs::u8path(argv[2]),document);
            std::cout << "Saved " << path.u8string() << '\n'; return 0;
        }
        if (command=="queue" && argc>=6) {
            auto recipe=readRecipeFile(fs::u8path(argv[4]));
            std::vector<fs::path> files;
            for (int i=5;i<argc;++i) files.push_back(fs::u8path(argv[i]));
            std::atomic<bool> cancel{false};
            auto report=processQueue(files,fs::u8path(argv[2]),"."+argv[3],recipe,cancel);
            std::size_t successes=0, failures=0, cancelled=0;
            for (const auto& entry:report.entries) {
                if (entry.state==QueueState::Published) {
                    ++successes; std::cout<<"Saved "<<entry.destination.u8string()<<'\n';
                } else if (entry.state==QueueState::Cancelled) {
                    ++cancelled; std::cout<<"Cancelled "<<entry.source.u8string()<<'\n';
                } else {
                    ++failures; std::cout<<"Failed "<<entry.source.u8string()<<": "<<entry.error<<'\n';
                }
            }
            std::cout<<successes<<" succeeded, "<<failures<<" failed, "<<cancelled<<" cancelled.\n";
            return failures || cancelled ? 2 : 0;
        }
        if (command == "inspect" && (argc == 5 || argc == 6)) {
            auto image=readImage(fs::u8path(argv[2]));
            const int x=coordinate(argv[3]), y=coordinate(argv[4]);
            auto value=inspectPixel(image,x,y);
            std::cout << "Pixel " << x << ',' << y << " RGB=";
            printPixel(value.value); std::cout << " HEX=" << value.hex << '\n';
            if (argc==6) {
                if (argv[5]!="sharpen" && argv[5]!="edges") throw std::invalid_argument("Choose sharpen or edges.");
                auto trace=traceSpatial(image,x,y,argv[5]=="edges");
                for (std::size_t i=0;i<trace.kernel.size();++i) {
                    std::cout << "Neighbour " << i << " coefficient=" << trace.kernel[i] << " RGB=";
                    printPixel(trace.neighbourhood[i]); std::cout << '\n';
                }
                std::cout << "Accumulated=" << trace.accumulated[0] << ',' << trace.accumulated[1] << ',' << trace.accumulated[2] << " Output=";
                printPixel(trace.output); std::cout << '\n';
            }
            return 0;
        }
        if ((command=="recipe-edit" || command=="recipe-batch") && argc==5) {
            auto recipe=readRecipeFile(fs::u8path(argv[4]));
            if (command=="recipe-batch") return runBatch(fs::u8path(argv[2]),fs::u8path(argv[3]),recipe,std::cout).failed ? 2 : 0;
            auto image=readImage(fs::u8path(argv[2])); recipe.pipeline.apply(image);
            auto dest=saveNew(fs::u8path(argv[3]),image);
            std::cout << "Saved " << dest.u8string() << '\n'; return 0;
        }
        if (argc < 5 || (command != "edit" && command != "batch")) {
            help();
            return 1;
        }
        auto recipe = makeRecipe(std::vector<std::string>(argv.begin() + 4, argv.end()));
        if (command == "batch")
            return runBatch(fs::u8path(argv[2]), fs::u8path(argv[3]), recipe, std::cout).failed ? 2 : 0;
        auto image = readImage(fs::u8path(argv[2]));
        recipe.pipeline.apply(image);
        auto dest = saveNew(fs::u8path(argv[3]), image);
        std::cout << "Saved " << dest.u8string() << " (" << image.getWidth() << 'x'
                  << image.getHeight() << ")\n";
        return 0;
    } catch (const EndOfInput &end) {
        if (end.unsaved) { std::cerr << "Input ended with unsaved changes.\n"; return 1; }
        std::cout << "\nGoodbye.\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << "Error: " << errorText(e) << '\n';
        return 1;
    }
}
