#include "RecipeDocument.hpp"
#include "BatchQueue.hpp"
#include "EditingSession.hpp"
#include "PixelAnalysis.hpp"
#include "Output.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <vector>
namespace fs=std::filesystem;
namespace {
unsigned checks=0;
void require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);++checks;}
template<class F> void rejects(F f){try{f();}catch(const std::exception&){++checks;return;}throw std::runtime_error("Expected rejection");}
std::string bytes(const fs::path& p){std::ifstream in(p,std::ios::binary); if(!in)throw std::runtime_error("read failed"); return {std::istreambuf_iterator<char>(in),{}};}
void put(const fs::path& p,const std::string& s){std::ofstream out(p,std::ios::binary);out<<s;out.close();if(!out)throw std::runtime_error("write failed");}
RecipeDocument parse(const std::string& s){std::istringstream in(s);return readRecipeDocument(in);}
bool same(Pixel a,Pixel b){return a.getRed()==b.getRed()&&a.getGreen()==b.getGreen()&&a.getBlue()==b.getBlue();}
std::array<int,3> channels(Pixel p){return {p.getRed(),p.getGreen(),p.getBlue()};}
void noStaging(const fs::path& dir){for(const auto& entry:fs::directory_iterator(dir))require(entry.path().filename().u8string().find(".pixelforge-tmp-")!=0,"Staging leak");}
void recipes(const fs::path& dir){
    const std::string header="PIXELFORGE-RECIPE 1\n";
    for(const auto& bad:std::vector<std::string>{"", "PIXELFORGE-RECIPE 2\n1 gray\n",header,header+"1 gray\n\n",header+"2 gray\n",header+"01 gray\n",header+"1gray\n",header+"1 brightness=999999999999999999999\n",header+"1 brightness=+-1\n",header+"1 crop=0,0,1,\n",header+"0 blur=-1\n",header+"1 gray;system\n",header+"1 "+std::string(129,'a'),header+"1 gray"+std::string(1,'\0')+"\n",header+"1 \xEF\xBB\xBFgray\n",std::string(1024*1024,'x')}) rejects([&]{(void)parse(bad);});
    std::string many=header;for(int i=0;i<128;++i)many+="1 gray\n";
    require(parse(many).steps.size()==128,"step limit accepted");rejects([&]{(void)parse(many+"1 gray\n");});
    auto d=parse("\xEF\xBB\xBFPIXELFORGE-RECIPE 1\r\n1 brightness=+24\r\n0 gray\r\n1 invert");
    std::ostringstream canonical;writeRecipeDocument(canonical,d);require(canonical.str()==header+"1 brightness=+24\n0 gray\n1 invert\n","canonical BOM/CRLF import");
    auto disabled=parse(header+"0 gray\n");rejects([&]{(void)disabled.compile();});
    const auto oversized=dir/"oversized.pfr";put(oversized,header+std::string(1024*1024,'x'));rejects([&]{(void)loadRecipeDocument(oversized);});
    const auto off=dir/"disabled.pfr";saveRecipeDocument(off,disabled);auto loadedOff=loadRecipeDocument(off);require(loadedOff.steps.size()==1&&!loadedOff.steps[0].enabled,"disabled document round trip");rejects([&]{(void)loadedOff.compile();});
    const auto file=dir/fs::u8path(u8"récipe-色.pfr");const auto saved=saveRecipeDocument(file,d);require(fs::equivalent(saved,file),"recipe saved at expected path");require(bytes(file)==canonical.str(),"canonical bytes");
    std::ostringstream again;writeRecipeDocument(again,loadRecipeDocument(file));require(again.str()==canonical.str(),"reload deterministic");
    rejects([&]{saveRecipeDocument(file,disabled);});require(bytes(file)==canonical.str(),"collision protected");
    rejects([&]{saveRecipeDocument(dir/"missing"/"recipe.pfr",d);});
    const auto invalid=dir/"invalid.pfr";rejects([&]{saveRecipeDocument(invalid,RecipeDocument{{{true,"brightness=999"}}});});require(!fs::exists(invalid),"invalid not published");
    const auto fail=dir/"fail.pfr";rejects([&]{publishNewFile(fail,[](const fs::path& p){put(p,"partial");throw std::runtime_error("fault before publication");});});require(!fs::exists(fail),"failed write not published");
    const auto race=dir/"race.pfr";rejects([&]{publishNewFile(race,[&](const fs::path& p){put(p,"candidate");put(race,"winner");});});require(bytes(race)=="winner","publication race protects winner");noStaging(dir);
    Image im(2,2);im.setPixel(0,0,Pixel(1,2,3));EditingSession s(im);s.apply(makeRecipe({"invert"}));const auto prior=s.image().getPixel(0,0);const auto history=s.history();
    rejects([&]{s.apply(parse(header+"1 brightness=1\n1 crop=99,0,1,1\n").compile());});
    require(same(prior,s.image().getPixel(0,0))&&s.history()==history&&s.dirty()&&s.canUndo()&&s.image().getWidth()==2,"recipe failure transactional");
}
void batches(const fs::path& dir){
    auto a=dir/"a",b=dir/"b",out=dir/"out";fs::create_directories(a);fs::create_directories(b);fs::create_directories(out);
    Image im(2,1);im.setPixel(0,0,Pixel(1,2,3));auto p=saveNew(a/fs::u8path(u8"色.png"),im),q=saveNew(b/p.filename(),im);auto original=bytes(p);auto collision=saveNew(out/p.filename(),im);auto collisionBytes=bytes(collision);auto corrupt=a/"bad.png";put(corrupt,"not image");auto recipe=makeRecipe({"invert"});std::atomic<bool> cancel{false};
    auto report=processQueue({p,q,p,corrupt},out,".png",recipe,cancel);
    require(report.entries.size()==4,"all entries returned");for(int i=0;i<3;++i){require(report.entries[i].state==QueueState::Published,"valid input published");require(report.entries[i].destination!=collision,"destination no overwrite");for(int j=0;j<i;++j)require(report.entries[i].destination!=report.entries[j].destination,"unique destinations");}
    require(report.entries[3].state==QueueState::Failed&&!report.entries[3].error.empty(),"corrupt failure");require(bytes(collision)==collisionBytes&&bytes(p)==original,"inputs and collision preserved");
    auto alias=processQueue({p},a,".png",recipe,cancel);require(alias.entries[0].state==QueueState::Published&&alias.entries[0].destination!=p&&bytes(p)==original,"output aliases source directory safely");
    auto invalid=dir/"not-directory";put(invalid,"file");auto bad=processQueue({p,q},invalid,".png",recipe,cancel);require(bad.entries.size()==2&&bad.entries[0].state==QueueState::Failed&&bad.entries[1].state==QueueState::Failed,"destination failure returns final statuses");require(bytes(invalid)=="file","invalid destination preserved");
    cancel=true;auto unused=dir/"unused";auto pre=processQueue({p,q},unused,".png",recipe,cancel);require(!fs::exists(unused)&&pre.entries[0].state==QueueState::Cancelled&&pre.entries[1].state==QueueState::Cancelled,"pre-cancel no filesystem effects");
    cancel=false;std::size_t seen=0;auto stop=processQueue({p,q,corrupt},out,".png",recipe,cancel,[&](const QueueEntry& e,std::size_t n,std::size_t total){require(total==3&&n==++seen,"progress order");if(n==1){require(e.state==QueueState::Published&&fs::is_regular_file(e.destination),"publication precedes callback");cancel=true;}throw std::runtime_error("notification failure");});
    require(stop.entries[0].state==QueueState::Published&&stop.entries[1].state==QueueState::Cancelled&&stop.entries[2].state==QueueState::Cancelled&&stop.notificationFailures==3&&seen==3,"post-publication cancel and observer failures");
    noStaging(out);noStaging(a);
}
void lab(){
    const std::array<int,5> levels={0,1,127,254,255};
    for(int r:levels)for(int g:levels)for(int b:levels){Image im(1,1);im.setPixel(0,0,Pixel(r,g,b));auto read=inspectPixel(im,0,0);require(same(read.value,Pixel(r,g,b))&&std::stoul(read.hex.substr(1),nullptr,16)==static_cast<unsigned>(r*65536+g*256+b),"RGB HEX independent");}
    for(auto dim:std::vector<std::pair<int,int>>{{1,1},{1,7},{7,1},{3,5},{8,6}}){Image im(dim.first,dim.second);for(int y=0;y<dim.second;++y)for(int x=0;x<dim.first;++x)im.setPixel(x,y,Pixel((x+y)%2?255:0,(31*x+83*y)%256,(255-17*x-29*y+512)%256));
        for(bool edges:{false,true}){Image filtered=im;makeRecipe({edges?"edges":"sharpen"}).pipeline.apply(filtered);
            for(int y=0;y<dim.second;++y)for(int x=0;x<dim.first;++x){auto t=traceSpatial(im,x,y,edges);std::array<int,3> expected{};const std::array<int,9> k={0,-1,0,-1,edges?4:5,-1,0,-1,0};require(t.kernel==k,"kernel");
                for(int i=0;i<9;++i){auto p=im.getPixel(std::max(0,std::min(dim.first-1,x+i%3-1)),std::max(0,std::min(dim.second-1,y+i/3-1)));require(same(p,t.neighbourhood[i]),"clamped neighbour");auto c=channels(p);for(int j=0;j<3;++j)expected[j]+=k[i]*c[j];}
                require(expected==t.accumulated,"independent accumulations");for(auto& c:expected)c=std::max(0,std::min(255,edges?std::abs(c):c));require(channels(t.output)==expected&&channels(filtered.getPixel(x,y))==expected,"independent output and engine");
            }
        }
        rejects([&]{traceSpatial(im,dim.first,0,false);});rejects([&]{inspectPixel(im,0,-1);});
    }
}
void alignment(){
    Image im(8,6);EditingSession s(im);s.apply(makeRecipe({"brightness=3","contrast=150"}));require(preservesCoordinates(s.history()),"colour history aligned");
    for(auto token:{"flip-h","flip-v","rotate=90","rotate=180","rotate=270","resize=8,6","crop=0,0,8,6","fit=8,6","thumbnail"}){auto r=makeRecipe({token});require(!preservesCoordinates(r.steps),"geometry preview must fall back");s.apply(r);require(!preservesCoordinates(s.history()),"geometry history fallback");require(s.undo()&&preservesCoordinates(s.history()),"undo restores alignment");}
    s.apply(makeRecipe({"vintage","rotate=180","gray"}));require(!preservesCoordinates(s.history()),"multistep fallback");require(s.reset()&&preservesCoordinates(s.history()),"reset aligned");require(s.undo()&&!preservesCoordinates(s.history()),"undo reset recovers invalid alignment");EditingSession replacement(im);require(preservesCoordinates(replacement.history()),"replacement aligned");
    require(preservesCoordinates(makeRecipe({"document","bw","vintage","pixelate=2","blur=1"}).steps),"nongeometry presets aligned");require(!preservesCoordinates({"future-transform"}),"unknown fallback");
}
}
int main(){try{auto dir=fs::temp_directory_path()/("pf-r1-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));if(!fs::create_directory(dir))throw std::runtime_error("temp collision");struct Cleanup{fs::path p;~Cleanup(){std::error_code e;fs::remove_all(p,e);}} cleanup{dir};recipes(dir);batches(dir);lab();alignment();std::cout<<"Forge R1 targeted assertions: "<<checks<<" passed.\n";return 0;}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
