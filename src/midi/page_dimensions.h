#pragma once
#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>

namespace jubelle::output {
using U=std::uint64_t;
inline U even(U n,U d) {
    const auto a=n/d,r=n%d;
    return a+(r>d-r || (r==d-r && a%2));
}
inline std::string decimal(U scaled) {
    auto f=std::to_string(scaled%10000);
    return std::to_string(scaled/10000)+"."+std::string(4-f.size(),'0')+f;
}
struct Page {
    std::string pdfBox,svgWidth,svgHeight,viewBox;
    U pixelsWide,pixelsHigh,perMetre;
};
inline std::optional<Page> dimensions(std::uint32_t widthUm,std::uint32_t heightUm,
                                      unsigned widthQ,unsigned heightQ,unsigned dpi) {
    if (!widthUm || !heightUm || !widthQ || !heightQ || dpi<36 || dpi>1200) return {};
    auto points=[](U um){return decimal(even(um*720000,25400));};
    auto pixels=[dpi](U um){return even(um*dpi,25400);};
    if (!pixels(widthUm) || !pixels(heightUm)) return {};
    return Page{"[0 0 "+points(widthUm)+" "+points(heightUm)+"]",
                decimal(U(widthUm)*10)+"mm",decimal(U(heightUm)*10)+"mm",
                "0 0 "+std::to_string(widthQ)+" "+std::to_string(heightQ),
                pixels(widthUm),pixels(heightUm),even(U(dpi)*10000,254)};
}
enum class Format { grey, rgb, rgba };
struct Pixels {
    Format format=Format::grey;
    bool observe(unsigned r,unsigned g,unsigned b,unsigned a) {
        if (a>255 || std::max({r,g,b})>a) return false;
        if (a!=255) format=Format::rgba;
        else if (format==Format::grey && (r!=g || g!=b)) format=Format::rgb;
        return true;
    }
    static std::optional<unsigned> straight(unsigned channel,unsigned alpha) {
        if (channel>alpha || alpha>255) return {};
        return alpha ? unsigned(even(channel*255,alpha)) : 0;
    }
};
}
