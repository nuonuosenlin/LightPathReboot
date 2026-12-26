#pragma once
#include <algorithm>
#include <array>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

struct Profile {
    int unlocked=1, quality=2, resolution=0, sensitivity=4, volume=8;
    bool finished=false, assist=false, muted=false;

    float speed() const { return .25f*sensitivity; }
    std::array<bool,5> effects() const {
        return {quality>0,quality==2,quality==2,quality>0,true};
    }
    static constexpr int widths[]={1280,1600,1920};
    int width() const { return widths[resolution]; }
    int height() const { return width()*9/16; }

    bool advance(int stage,bool complete){
        if(stage<=unlocked && (!complete || finished)) return false;
        unlocked=std::max(unlocked,stage);
        finished|=complete;
        return true;
    }
    static std::filesystem::path location(){
#ifdef _WIN32
        if(auto dir=_wgetenv(L"LOCALAPPDATA"))
            return std::filesystem::path(dir)/L"LightPathReboot"/L"profile.txt";
#else
        if(auto dir=std::getenv("HOME"))
            return std::filesystem::path(dir)/".lightpath"/"profile.txt";
#endif
        return {};
    }
    bool load(const std::filesystem::path& path){
        std::ifstream in(path);
        std::string version,extra;
        Profile p;
        if(!(in>>version>>p.unlocked>>p.finished>>p.quality>>p.resolution>>p.sensitivity
               >>p.assist>>p.volume>>p.muted) || version!="LPR1" || in>>extra ||
           p.unlocked<1 || p.unlocked>4 || (p.finished && p.unlocked!=4) ||
           p.quality<0 || p.quality>2 || p.resolution<0 || p.resolution>2 ||
           p.sensitivity<1 || p.sensitivity>8 || p.volume<0 || p.volume>10) return false;
        *this=p;
        return true;
    }
    bool save(const std::filesystem::path& path) const {
        if(path.empty()) return false;
        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(),ec);
        if(ec) return false;
        auto temp=path;
        temp+=".tmp";
        std::ofstream out(temp);
        out<<"LPR1 "<<unlocked<<' '<<finished<<' '<<quality<<' '<<resolution<<' '
           <<sensitivity<<' '<<assist<<' '<<volume<<' '<<muted<<'\n';
        out.close();
        if(!out) return false;
        std::filesystem::rename(temp,path,ec);
        return !ec;
    }
};
