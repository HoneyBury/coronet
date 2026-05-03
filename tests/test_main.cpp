// SPDX-License-Identifier: MIT
#include <gtest/gtest.h>

#include "coronet/log/logger.hpp"

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    coronet::log::init("coronet-tests", coronet::log::Level::warn);
    return RUN_ALL_TESTS();
}
