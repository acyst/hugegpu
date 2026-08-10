// SPDX-License-Identifier: GPL-2.0-only
#include "kext/device/DeviceIdentity.h"
#include "shared/abi/DiagnosticAbi.h"
#include "tests/support/TestHarness.h"

using hugegpu::DecodedBoot0;
using hugegpu::DeviceIdentity;
using hugegpu::IdentityDecodeStatus;
using hugegpu::IdentityReadSamples;
using hugegpu::IdentityReadValidation;
using hugegpu::PciIdentityInput;
using hugegpu::TuringChipset;
using hugegpu::decodeTuringBoot0;
using hugegpu::identityMatchesExpectedChipset;
using hugegpu::turingChipsetName;
using hugegpu::validateIdentityReadSamples;

namespace {

// Synthetic vectors derived from Nouveau nvkm_device_ctor at fixed commit
// b643e495ae92e2aa75a54c557a756e02f049781d: chipset is BOOT0 bits 28:20 and
// revision is bits 7:0. Supported values follow nvkm/engine/device/base.c.
constexpr uint32_t syntheticBoot0(TuringChipset chipset, uint8_t revision)
{
    return (static_cast<uint32_t>(chipset) << 20) | revision;
}

void expectDecode(hugegpu::test::TestContext &context,
                  TuringChipset chipset,
                  uint8_t revision)
{
    const DecodedBoot0 decoded = decodeTuringBoot0(syntheticBoot0(chipset, revision));
    HG_EXPECT(context, decoded.status == IdentityDecodeStatus::Valid);
    HG_EXPECT(context, decoded.chipset == chipset);
    HG_EXPECT(context, decoded.chipRevision == revision);
}

} // namespace

int main()
{
    hugegpu::test::TestContext context;

    expectDecode(context, TuringChipset::Tu102, 0x01);
    expectDecode(context, TuringChipset::Tu104, 0x02);
    expectDecode(context, TuringChipset::Tu106, 0x03);
    expectDecode(context, TuringChipset::Tu117, 0x04);
    expectDecode(context, TuringChipset::Tu116, 0x05);

    const DecodedBoot0 inaccessible = decodeTuringBoot0(0xffffffffU);
    HG_EXPECT(context, inaccessible.status == IdentityDecodeStatus::DeviceInaccessible);
    HG_EXPECT(context, inaccessible.rawBoot0 == 0xffffffffU);
    HG_EXPECT(context, inaccessible.chipset == TuringChipset::Unknown);
    HG_EXPECT(context, inaccessible.chipRevision == 0xffU);

    const DecodedBoot0 unknown = decodeTuringBoot0(0x161000a1U);
    HG_EXPECT(context, unknown.status == IdentityDecodeStatus::UnsupportedChipset);
    HG_EXPECT(context, unknown.rawBoot0 == 0x161000a1U);
    HG_EXPECT(context, unknown.chipset == TuringChipset::Unknown);
    HG_EXPECT(context, unknown.chipRevision == 0xa1U);

    const DeviceIdentity identity = {
        PciIdentityInput{0x10deU, 0x0001U, 0x10deU, 0x0001U, 0, 0, 0, 3},
        syntheticBoot0(TuringChipset::Tu106, 0x09),
        0,
        TuringChipset::Tu106,
        0x09,
    };
    HG_EXPECT(context, identityMatchesExpectedChipset(identity, TuringChipset::Tu106));
    HG_EXPECT(context, !identityMatchesExpectedChipset(identity, TuringChipset::Tu104));

    DeviceIdentity mismatch = identity;
    mismatch.pci.vendorId = 0x1234U;
    HG_EXPECT(context, !identityMatchesExpectedChipset(mismatch, TuringChipset::Tu106));
    mismatch = identity;
    mismatch.boot0 = syntheticBoot0(TuringChipset::Tu104, 0x09);
    HG_EXPECT(context, !identityMatchesExpectedChipset(mismatch, TuringChipset::Tu106));
    mismatch = identity;
    mismatch.boot0 = 0xffffffffU;
    HG_EXPECT(context, !identityMatchesExpectedChipset(mismatch, TuringChipset::Tu106));
    mismatch = identity;
    mismatch.chipRevision++;
    HG_EXPECT(context, !identityMatchesExpectedChipset(mismatch, TuringChipset::Tu106));

    HG_EXPECT(context, turingChipsetName(TuringChipset::Tu102)[2] == '1');
    HG_EXPECT(context, turingChipsetName(TuringChipset::Tu104)[4] == '4');
    HG_EXPECT(context, turingChipsetName(TuringChipset::Tu106)[4] == '6');
    HG_EXPECT(context, turingChipsetName(TuringChipset::Tu117)[4] == '7');
    HG_EXPECT(context, turingChipsetName(TuringChipset::Tu116)[4] == '6');
    HG_EXPECT(context, turingChipsetName(TuringChipset::Unknown)[0] == 'U');
    HG_EXPECT(context, turingChipsetName(static_cast<TuringChipset>(0xffffU))[0] == 'U');

    const uint32_t validBoot0 = syntheticBoot0(TuringChipset::Tu106, 0x09);
    IdentityReadSamples samples = {
        {validBoot0, validBoot0, validBoot0},
        {0x12345678U, 0x12345678U, 0x12345678U},
    };
    auto readResult = validateIdentityReadSamples(samples);
    HG_EXPECT(context, readResult.status == IdentityReadValidation::Valid);
    HG_EXPECT(context, readResult.boot0 == validBoot0);
    HG_EXPECT(context, readResult.boot1 == 0x12345678U);
    HG_EXPECT(context, readResult.decodedBoot0.chipset == TuringChipset::Tu106);

    samples.boot0[2] = validBoot0 + 1U;
    readResult = validateIdentityReadSamples(samples);
    HG_EXPECT(context, readResult.status == IdentityReadValidation::Unstable);
    HG_EXPECT(context, readResult.boot0 == validBoot0);
    samples.boot0[2] = validBoot0;
    samples.boot1[1]++;
    readResult = validateIdentityReadSamples(samples);
    HG_EXPECT(context, readResult.status == IdentityReadValidation::Unstable);
    samples.boot1[1]--;

    samples.boot0[1] = 0xffffffffU;
    readResult = validateIdentityReadSamples(samples);
    HG_EXPECT(context, readResult.status == IdentityReadValidation::AllOnes);
    HG_EXPECT(context, readResult.boot0 == validBoot0);
    samples.boot0[1] = validBoot0;
    samples.boot1[2] = 0xffffffffU;
    readResult = validateIdentityReadSamples(samples);
    HG_EXPECT(context, readResult.status == IdentityReadValidation::AllOnes);
    samples.boot1[2] = 0x12345678U;

    const uint32_t unsupportedBoot0 = 0x161000a1U;
    for (size_t index = 0; index < hugegpu::kIdentityReadSampleCount; index++) {
        samples.boot0[index] = unsupportedBoot0;
    }
    readResult = validateIdentityReadSamples(samples);
    HG_EXPECT(context, readResult.status == IdentityReadValidation::UnsupportedChipset);
    HG_EXPECT(context, readResult.boot0 == unsupportedBoot0);

    return context.finish("DeviceIdentityTests");
}
