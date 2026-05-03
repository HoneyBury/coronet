// SPDX-License-Identifier: MIT
#pragma once

#include <algorithm>
#include <cassert>
#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "coronet/base/types.hpp"

namespace coronet::net {

/// Non-owning, growable byte buffer with explicit reader / writer indices.
///
/// Memory layout::
///
///     +-------------------+------------------+------------------+
///     | prependable bytes |  readable bytes  |  writable bytes  |
///     +-------------------+------------------+------------------+
///     |                   |                  |                  |
///     0      <=      reader_index_  <=   writer_index_  <=     size
///
/// Inspired by muduo's buffer design; read-heavy paths are zero-copy.
class Buffer {
public:
    static constexpr usize kInitialSize   = 1024;
    static constexpr usize kPrependSize   = 8;
    static constexpr usize kDefaultPrepend = kPrependSize;

    explicit Buffer(usize initial = kInitialSize)
        : data_(kPrependSize + initial),
          reader_index_{kPrependSize},
          writer_index_{kPrependSize} {}

    [[nodiscard]] usize readable_bytes()   const noexcept { return writer_index_ - reader_index_; }
    [[nodiscard]] usize writable_bytes()   const noexcept { return data_.size() - writer_index_; }
    [[nodiscard]] usize prependable_bytes()const noexcept { return reader_index_; }

    [[nodiscard]] const char* peek() const noexcept { return &data_[reader_index_]; }
    [[nodiscard]] char*       begin_write()         noexcept { return &data_[writer_index_]; }
    [[nodiscard]] const char* begin_write() const   noexcept { return &data_[writer_index_]; }

    /// Drop the first `len` bytes of readable data.
    void retrieve(usize len) noexcept {
        assert(len <= readable_bytes());
        if (len < readable_bytes()) {
            reader_index_ += len;
        } else {
            retrieve_all();
        }
    }
    void retrieve_all() noexcept {
        reader_index_ = kPrependSize;
        writer_index_ = kPrependSize;
    }

    std::string retrieve_all_as_string() {
        return retrieve_as_string(readable_bytes());
    }
    std::string retrieve_as_string(usize len) {
        assert(len <= readable_bytes());
        std::string out(peek(), len);
        retrieve(len);
        return out;
    }
    [[nodiscard]] std::string_view view() const noexcept {
        return {peek(), readable_bytes()};
    }

    /// Append `len` bytes from `data`.
    void append(const char* data, usize len) {
        ensure_writable(len);
        std::memcpy(begin_write(), data, len);
        has_written(len);
    }
    void append(std::string_view sv) { append(sv.data(), sv.size()); }
    void append_span(std::span<const char> sp) { append(sp.data(), sp.size()); }

    void has_written(usize len) noexcept {
        assert(len <= writable_bytes());
        writer_index_ += len;
    }

    /// Ensure at least `len` writable bytes; grow if necessary.
    void ensure_writable(usize len) {
        if (writable_bytes() < len) {
            grow(len);
        }
    }

    /// Read directly from `fd` into the buffer, extending as needed.
    /// Returns the number of bytes read (0 => EOF, -1 => error).
    ssize_t read_from_fd(int fd, int* saved_errno);

    /// Prepend `len` bytes in front of the current readable data (no copy).
    void prepend(const void* data, usize len) {
        assert(len <= prependable_bytes());
        reader_index_ -= len;
        std::memcpy(&data_[reader_index_], data, len);
    }

private:
    void grow(usize len) {
        if (writable_bytes() + prependable_bytes() < len + kPrependSize) {
            data_.resize(writer_index_ + len);
        } else {
            const auto readable = readable_bytes();
            std::copy(data_.begin() + static_cast<ssize_t>(reader_index_),
                      data_.begin() + static_cast<ssize_t>(writer_index_),
                      data_.begin() + static_cast<ssize_t>(kPrependSize));
            reader_index_ = kPrependSize;
            writer_index_ = reader_index_ + readable;
        }
    }

    std::vector<char> data_;
    usize             reader_index_;
    usize             writer_index_;
};

}  // namespace coronet::net
