// SPDX-License-Identifier: MIT
#pragma once

namespace coronet::base {

/// Mix-in base class forbidding copy; derived types remain move-constructible
/// unless the derived explicitly deletes move as well.
class Noncopyable {
public:
    Noncopyable(const Noncopyable&)            = delete;
    Noncopyable& operator=(const Noncopyable&) = delete;

protected:
    Noncopyable()  = default;
    ~Noncopyable() = default;

    Noncopyable(Noncopyable&&)            noexcept = default;
    Noncopyable& operator=(Noncopyable&&) noexcept = default;
};

}  // namespace coronet::base
