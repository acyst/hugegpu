// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_TESTS_MOCK_MOCKPCIDEVICE_H
#define HUGEGPU_TESTS_MOCK_MOCKPCIDEVICE_H

#include "kext/device/StartupCleanup.h"

namespace hugegpu::test {

struct MockPciDevice {
    StartupOwnership ownership = {};
};

} // namespace hugegpu::test

#endif
