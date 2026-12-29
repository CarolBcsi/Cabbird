#pragma once

#include <string>
#include <string_view>
#include <memory>
#include <mutex>
#ifdef KIBO_OPENCC
#include <opencc/opencc.h>
#elif defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace kibo::web {

// Only run on a missing traditional label. The external site's original text,
// Japanese characters, keys, links and player statistics are untouched.
inline std::string Traditional(std::string_view text) {
    if (text.empty()) return {};
    // The platform fallback maps 采礦 and 採礦 differently. Keep the job
    // name used by the Traditional guide, its search form and the digest.
    if (text=="采矿") return "採礦";
    if (text=="采矿先锋") return "採礦先鋒";
    if (text=="采矿直觉") return "採礦直覺";
#ifdef KIBO_OPENCC
    struct Converter {
        std::mutex mutex;
        opencc_t token=opencc_open("s2tw.json");
        bool ready() const { return token && token!=reinterpret_cast<opencc_t>(-1); }
        ~Converter() { if (ready()) opencc_close(token); }
    };
    static Converter converter;
    if (converter.ready()) {
        std::lock_guard guard(converter.mutex);
        auto* converted=opencc_convert_utf8(converter.token,text.data(),text.size());
        if (converted) {
            std::unique_ptr<char,decltype(&opencc_convert_utf8_free)> hold(converted,opencc_convert_utf8_free);
            return std::string(hold.get());
        }
    }
#elif defined(_WIN32)
    // Windows previews have a built-in character mapping service.
    const int count=static_cast<int>(text.size());
    std::wstring input(text.size(),L'\0');
    const int chars=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text.data(),count,input.data(),count);
    std::wstring value(chars>0 ? chars*2 : 1,L'\0');
    const int n=chars ? LCMapStringEx(L"zh-TW",LCMAP_TRADITIONAL_CHINESE,input.data(),chars,value.data(),
                                      static_cast<int>(value.size()),nullptr,nullptr,0) : 0;
    if (n>0) {
        std::string bytes(n*4,'\0');
        const int size=WideCharToMultiByte(CP_UTF8,0,value.data(),n,bytes.data(),static_cast<int>(bytes.size()),nullptr,nullptr);
        if (size) { bytes.resize(size);return bytes; }
    }
#endif
    return std::string(text);
}

} // namespace kibo::web
