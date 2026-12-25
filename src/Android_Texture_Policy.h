#pragma once
// Portable dimensions/memory policy. Android renderer calls this at upload.
#include <algorithm>
#include <cmath>
#include <utility>
namespace AppealTexturePolicy {
inline int AutoCap(int ramMB) {
    return ramMB<=0 ? 1024 : ramMB<=2048 ? 512 : ramMB<=4096 ? 1024 : ramMB<=6144 ? 2048 : 4096;
}
inline int Cap(int ramMB,int requested,int hardware) {
    int requestedCap=requested>0 ? std::clamp(requested,256,8192) : AutoCap(ramMB);
    return hardware>0?std::min(hardware,requestedCap):requestedCap;
}
inline std::pair<int,int> Fit(int width,int height,int cap) {
    if(width<=0||height<=0||cap<=0)return {0,0};
    int largest=std::max(width,height);
    if(largest<=cap)return {width,height};
    const double scale=double(cap)/largest;
    return {std::clamp(int(std::lround(width*scale)),1,cap),std::clamp(int(std::lround(height*scale)),1,cap)};
}
}
