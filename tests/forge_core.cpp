#include "RecipeDocument.hpp"
#include "PixelAnalysis.hpp"
#include "BatchQueue.hpp"
#include "EditingSession.hpp"
#include "Output.hpp"
#include <chrono>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <filesystem>
namespace fs=std::filesystem;
void check(bool ok,const char* description) {if(!ok) throw std::runtime_error(description);}
template<class F> void rejects(F f) {try {f();} catch(const std::exception&) {return;} throw std::runtime_error("Expected failure");}
bool eq(Pixel a,Pixel b) {return a.getRed()==b.getRed()&&a.getGreen()==b.getGreen()&&a.getBlue()==b.getBlue();}
int main() {
 try {
    std::istringstream input("PIXELFORGE-RECIPE 1\r\n1 brightness=40\r\n0 gray\r\n1 invert\r\n");
    auto doc=readRecipeDocument(input); std::ostringstream out; writeRecipeDocument(out,doc);
    check(out.str()=="PIXELFORGE-RECIPE 1\n1 brightness=40\n0 gray\n1 invert\n","Recipe canonical round trip");
    Image image(3,2); image.setPixel(0,0,Pixel(230,20,1));
    EditingSession session(image); session.apply(doc.compile());
    check(eq(session.image().getPixel(0,0),Pixel(0,195,214)),"Recipe applies enabled steps in order");
    std::swap(doc.steps[0],doc.steps[2]); auto reordered=image; doc.compile().pipeline.apply(reordered);
    check(eq(reordered.getPixel(0,0),Pixel(65,255,255)),"Reordering changes actual output");
    check(session.undo() && eq(session.image().getPixel(0,0),image.getPixel(0,0)),"Recipe is one transactional edit");
    for (auto bad:{"PIXELFORGE-RECIPE 2\n1 gray\n","PIXELFORGE-RECIPE 1\n0 brightness=256\n","PIXELFORGE-RECIPE 1\n1 gray;exec\n","PIXELFORGE-RECIPE 1\n2 gray\n","PIXELFORGE-RECIPE 1\n"}) rejects([&]{std::istringstream b(bad);(void)readRecipeDocument(b);});
    rejects([]{std::istringstream b("PIXELFORGE-RECIPE 1\n1 "+std::string(200,'a'));(void)readRecipeDocument(b);});
    rejects([]{RecipeDocument d{{{false,"gray"}}};(void)d.compile();});
    rejects([]{RecipeDocument d;d.steps.resize(129,{true,"gray"});d.validate();});
    check(preservesCoordinates(makeRecipe({"vintage","sharpen"}).steps),"Pointwise/spatial comparison alignment");
    for(auto token:{"rotate=180","flip-h","resize=3,2","fit=3,2","crop=0,0,3,2"}) check(!preservesCoordinates(makeRecipe({token}).steps),"Geometry must not imply correspondence");
    check(!preservesCoordinates({"unknown"}),"Unknown coordinate policy conservative");
    check(inspectPixel(image,0,0).hex=="#E61401","Exact HEX"); rejects([&]{inspectPixel(image,-1,0);});
    for(int y=0;y<2;++y)for(int x=0;x<3;++x)image.setPixel(x,y,Pixel(40+x*70+y*15,255-x*30-y*50,12+x*25+y*90));
    for(bool edges:{false,true}) {auto expected=image;makeRecipe({edges?"edges":"sharpen"}).pipeline.apply(expected);for(int y=0;y<2;++y)for(int x=0;x<3;++x){auto trace=traceSpatial(image,x,y,edges);check(eq(trace.output,expected.getPixel(x,y)),"Lab trace matches engine");}}
    auto one=Image(1,1);one.setPixel(0,0,Pixel(1,2,3));check(eq(traceSpatial(one,0,0,true).output,Pixel(0,0,0)),"Singleton boundary");
    auto temp=fs::temp_directory_path()/("pf-queue-test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    if(!fs::create_directory(temp))throw std::runtime_error("Temporary directory collision");
    struct Cleanup{fs::path p;~Cleanup(){std::error_code e;fs::remove_all(p,e);}} cleanup{temp};
    auto src=saveNew(temp/fs::u8path(u8"café.png"),image); auto dest=temp/"output";fs::create_directory(dest);
    auto collision=saveNew(dest/fs::u8path(u8"café.png"),one);
    std::atomic<bool> cancel{false};
    std::vector<std::size_t> observed; auto report=processQueue({src,src,temp/"missing.png"},dest,".png",makeRecipe({"invert"}),cancel,[&](const QueueEntry& e,std::size_t n,std::size_t total){if(total==3 && (n!=1 || e.state==QueueState::Published)) observed.push_back(n); cancel.store(true);throw std::runtime_error("Observer failure");});
    check(report.entries[0].state==QueueState::Published && report.entries[0].destination!=collision,"Collision protection");
    check(report.entries[1].state==QueueState::Cancelled&&report.entries[2].state==QueueState::Cancelled,"Cancellation between files");
    check(observed==std::vector<std::size_t>{1,2,3},"Progress emitted for all queue entries");
    check(report.notificationFailures==3,"Observer failures counted without reclassification");
    Image preserved;std::string err;check(Image::loadImage(collision,preserved,err)&&preserved.getWidth()==1,"Existing file unchanged");
    cancel=false;auto mixed=processQueue({temp/"missing.png",src},dest,".ppm",makeRecipe({"gray"}),cancel);
    check(mixed.entries[0].state==QueueState::Failed&&!mixed.entries[0].error.empty()&&mixed.entries[1].state==QueueState::Published,"Failure isolation and format");
    rejects([&]{processQueue({src},dest,".exe",makeRecipe({"gray"}),cancel);});
    std::cout<<"Forge core: recipe documents, exact inspection, convolution traces, alignment and batch queue checks passed.\n";
    return 0;
 } catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
