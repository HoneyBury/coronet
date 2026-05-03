// SPDX-License-Identifier: MIT
#include "coronet/net/buffer.hpp"

#include <errno.h>
#include <sys/uio.h>
#include <unistd.h>

#include <array>

namespace coronet::net {

ssize_t Buffer::read_from_fd(int fd, int* saved_errno) {
    // Scatter read: stack buffer provides an "overflow" target so we can
    // read up to 64 KiB in a single syscall even when the buffer is small.
    std::array<char, 65536> stack_buf{};

    iovec vec[2];
    const auto writable = writable_bytes();
    vec[0].iov_base = begin_write();
    vec[0].iov_len  = writable;
    vec[1].iov_base = stack_buf.data();
    vec[1].iov_len  = stack_buf.size();

    const int iovcnt = (writable < stack_buf.size()) ? 2 : 1;
    const ssize_t n  = ::readv(fd, vec, iovcnt);
    if (n < 0) {
        if (saved_errno != nullptr) {
            *saved_errno = errno;
        }
    } else if (static_cast<usize>(n) <= writable) {
        writer_index_ += static_cast<usize>(n);
    } else {
        writer_index_ = data_.size();
        append(stack_buf.data(), static_cast<usize>(n) - writable);
    }
    return n;
}

}  // namespace coronet::net
