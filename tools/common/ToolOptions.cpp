// SPDX-License-Identifier: GPL-2.0-only
#include "tools/common/ToolOptions.h"

#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

namespace hugegpu::tools {
namespace {

constexpr uint32_t kMaximumIterations = 100000U;
constexpr uint32_t kMaximumTimeoutMs = 600000U;

bool parseUint32(const char *text, uint32_t maximum, uint32_t *out)
{
    if (text == nullptr || text[0] == '\0') {
        return false;
    }
    errno = 0;
    char *end = nullptr;
    const unsigned long long value = strtoull(text, &end, 0);
    if (errno != 0 || end == text || *end != '\0' || value > maximum) {
        return false;
    }
    *out = static_cast<uint32_t>(value);
    return true;
}

bool parseUint64(const char *text, uint64_t *out)
{
    if (text == nullptr || text[0] == '\0') {
        return false;
    }
    errno = 0;
    char *end = nullptr;
    const unsigned long long value = strtoull(text, &end, 0);
    if (errno != 0 || end == text || *end != '\0') {
        return false;
    }
    *out = value;
    return true;
}

} // namespace

const char *parseStatusName(ParseStatus status)
{
    switch (status) {
    case ParseStatus::Ok:
        return "ok";
    case ParseStatus::UnknownOption:
        return "unknown option";
    case ParseStatus::MissingValue:
        return "missing option value";
    case ParseStatus::InvalidNumber:
        return "invalid numeric value";
    case ParseStatus::DuplicateOption:
        return "duplicate option";
    case ParseStatus::OutOfRange:
        return "value out of range";
    }
    return "unknown parse error";
}

ParseStatus parseToolOptions(int argc, const char *const *argv, ToolOptions *out)
{
    if (out == nullptr) {
        return ParseStatus::UnknownOption;
    }

    ToolOptions options;
    bool sawIterations = false;
    bool sawTimeout = false;
    bool sawSeed = false;
    bool sawJson = false;
    bool sawHelp = false;

    for (int index = 1; index < argc; index++) {
        const char *argument = argv[index];
        if (strcmp(argument, "-h") == 0 || strcmp(argument, "--help") == 0) {
            if (sawHelp) {
                return ParseStatus::DuplicateOption;
            }
            sawHelp = true;
            options.showHelp = true;
            continue;
        }

        const char *value = nullptr;
        if (index + 1 < argc) {
            value = argv[index + 1];
        }

        if (strcmp(argument, "--iterations") == 0) {
            if (sawIterations) {
                return ParseStatus::DuplicateOption;
            }
            if (value == nullptr) {
                return ParseStatus::MissingValue;
            }
            if (!parseUint32(value, kMaximumIterations, &options.iterations)) {
                return ParseStatus::InvalidNumber;
            }
            if (options.iterations == 0) {
                return ParseStatus::OutOfRange;
            }
            sawIterations = true;
            index++;
        } else if (strcmp(argument, "--timeout-ms") == 0) {
            if (sawTimeout) {
                return ParseStatus::DuplicateOption;
            }
            if (value == nullptr) {
                return ParseStatus::MissingValue;
            }
            if (!parseUint32(value, kMaximumTimeoutMs, &options.timeoutMs)) {
                return ParseStatus::InvalidNumber;
            }
            sawTimeout = true;
            index++;
        } else if (strcmp(argument, "--seed") == 0) {
            if (sawSeed) {
                return ParseStatus::DuplicateOption;
            }
            if (value == nullptr) {
                return ParseStatus::MissingValue;
            }
            if (!parseUint64(value, &options.seed)) {
                return ParseStatus::InvalidNumber;
            }
            sawSeed = true;
            index++;
        } else if (strcmp(argument, "--json") == 0) {
            if (sawJson) {
                return ParseStatus::DuplicateOption;
            }
            if (value == nullptr) {
                return ParseStatus::MissingValue;
            }
            options.jsonPath = value;
            sawJson = true;
            index++;
        } else {
            return ParseStatus::UnknownOption;
        }
    }

    *out = options;
    return ParseStatus::Ok;
}

} // namespace hugegpu::tools
