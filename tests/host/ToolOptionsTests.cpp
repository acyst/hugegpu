// SPDX-License-Identifier: GPL-2.0-only
#include "tools/common/ToolOptions.h"
#include "tests/support/TestHarness.h"

using hugegpu::tools::ParseStatus;
using hugegpu::tools::ToolOptions;
using hugegpu::tools::parseStatusName;
using hugegpu::tools::parseToolOptions;

int main()
{
    hugegpu::test::TestContext context;

    ToolOptions options;
    const char *valid[] = {
        "tool",
        "--iterations", "100",
        "--timeout-ms", "250",
        "--seed", "0x1234",
        "--json", "/tmp/out.json",
    };
    HG_EXPECT(context,
              parseToolOptions(9, valid, &options) == ParseStatus::Ok);
    HG_EXPECT(context, options.iterations == 100);
    HG_EXPECT(context, options.timeoutMs == 250);
    HG_EXPECT(context, options.seed == 0x1234U);
    HG_EXPECT(context, options.jsonPath != nullptr);
    HG_EXPECT(context, options.jsonPath[0] == '/');
    HG_EXPECT(context, !options.showHelp);

    const char *help[] = {"tool", "--help"};
    HG_EXPECT(context, parseToolOptions(2, help, &options) == ParseStatus::Ok);
    HG_EXPECT(context, options.showHelp);

    const char *unknown[] = {"tool", "--bogus"};
    HG_EXPECT(context, parseToolOptions(2, unknown, &options) == ParseStatus::UnknownOption);

    const char *missing[] = {"tool", "--seed"};
    HG_EXPECT(context, parseToolOptions(2, missing, &options) == ParseStatus::MissingValue);

    const char *badNumber[] = {"tool", "--seed", "0xzz"};
    HG_EXPECT(context,
              parseToolOptions(3, badNumber, &options) == ParseStatus::InvalidNumber);

    const char *duplicate[] = {"tool", "--seed", "1", "--seed", "2"};
    HG_EXPECT(context,
              parseToolOptions(5, duplicate, &options) == ParseStatus::DuplicateOption);

    const char *tooLarge[] = {"tool", "--iterations", "1000001"};
    HG_EXPECT(context,
              parseToolOptions(3, tooLarge, &options) == ParseStatus::InvalidNumber);

    const char *zeroIterations[] = {"tool", "--iterations", "0"};
    HG_EXPECT(context,
              parseToolOptions(3, zeroIterations, &options) == ParseStatus::OutOfRange);

    const char *hugeTimeout[] = {"tool", "--timeout-ms", "600001"};
    HG_EXPECT(context,
              parseToolOptions(3, hugeTimeout, &options) == ParseStatus::InvalidNumber);

    HG_EXPECT(context, parseStatusName(ParseStatus::Ok) != nullptr);
    HG_EXPECT(context, parseStatusName(static_cast<ParseStatus>(0xffU)) != nullptr);

    return context.finish("ToolOptionsTests");
}
