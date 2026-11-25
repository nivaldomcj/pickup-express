// Little-endian byte reader shared by the format parsers.
#pragma once

#include <cstdint>
#include <cstring>
#include <span>
#include <stdexcept>
#include <string>

namespace pux {

struct FormatError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

class Reader {
public:
    Reader(std::span<const uint8_t> data, std::string where)
        : data_(data), where_(std::move(where)) {}

    size_t left() const { return data_.size() - pos_; }
    bool empty() const { return pos_ == data_.size(); }
    size_t pos() const { return pos_; }
    const std::string& where() const { return where_; }

    std::span<const uint8_t> take(size_t n) {
        if (n > left())
            fail("read of " + std::to_string(n) + " bytes past the end");
        auto s = data_.subspan(pos_, n);
        pos_ += n;
        return s;
    }
    uint8_t u8() { return take(1)[0]; }
    uint16_t u16() {
        auto s = take(2);
        return static_cast<uint16_t>(s[0] | (s[1] << 8));
    }
    uint32_t u32() {
        auto s = take(4);
        return uint32_t(s[0]) | uint32_t(s[1]) << 8 | uint32_t(s[2]) << 16 | uint32_t(s[3]) << 24;
    }
    float f32() {
        uint32_t v = u32();
        float f;
        std::memcpy(&f, &v, 4);
        return f;
    }

    [[noreturn]] void fail(const std::string& what) const {
        throw FormatError(where_ + ": " + what);
    }

private:
    std::span<const uint8_t> data_;
    size_t pos_ = 0;
    std::string where_;
};

}  // namespace pux
