// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_TOOLS_COMMON_TOOLOPTIONS_H
#define HUGEGPU_TOOLS_COMMON_TOOLOPTIONS_H

#include <stdint.h>

namespace hugegpu::tools {

struct ToolOptions {
    uint32_t iterations = 1;
    uint32_t timeoutMs = 5000;
    uint64_t seed = 0;
    const char *jsonPath = nullptr;
    bool showHelp = false;
};

enum class ParseStatus : uint8_t {
    Ok = 0,
    UnknownOption,
    MissingValue,
    InvalidNumber,
    DuplicateOption,
    OutOfRange,
};

const char *parseStatusName(ParseStatus status);

ParseStatus parseToolOptions(int argc, const char *const *argv, ToolOptions *out);

} // namespace hugegpu::tools

#endif
