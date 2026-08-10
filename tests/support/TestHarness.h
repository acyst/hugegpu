// SPDX-License-Identifier: GPL-2.0-only
#ifndef HUGEGPU_TESTS_SUPPORT_TESTHARNESS_H
#define HUGEGPU_TESTS_SUPPORT_TESTHARNESS_H

#include <stdint.h>
#include <stdio.h>

namespace hugegpu::test {

class TestContext {
public:
    void expect(bool condition, const char *expression, const char *file, int line)
    {
        checks_++;
        if (!condition) {
            failures_++;
            fprintf(stderr, "%s:%d: expectation failed: %s\n", file, line, expression);
        }
    }

    int finish(const char *suiteName) const
    {
        if (failures_ != 0) {
            fprintf(stderr, "%s: %u of %u checks failed\n", suiteName, failures_, checks_);
            return 1;
        }

        printf("%s: %u checks passed\n", suiteName, checks_);
        return 0;
    }

private:
    uint32_t checks_ = 0;
    uint32_t failures_ = 0;
};

} // namespace hugegpu::test

#define HG_EXPECT(context, expression) \
    (context).expect((expression), #expression, __FILE__, __LINE__)

#endif
