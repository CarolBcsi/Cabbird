#pragma once

#include <openssl/sha.h>
#include <string>
#include <string_view>

namespace kibo {

inline std::string Sha256Hex(std::string_view packet) {
    constexpr char digits[] = "0123456789abcdef";
    unsigned char hash[SHA256_DIGEST_LENGTH]{};
    if (!SHA256(reinterpret_cast<const unsigned char*>(packet.data()), packet.size(), hash)) return {};
    std::string hex;
    hex.reserve(64);
    for (auto b : hash) {
        hex += digits[b >> 4];
        hex += digits[b & 15];
    }
    return hex;
}

} // namespace kibo
