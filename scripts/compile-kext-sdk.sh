#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-only
# Compile the real HugeGPU Kext sources against the macOS SDK and the exact
# matching KDK kernel version, then link the kext Mach-O. Reports only
# "sdk-compiled" (sources + link), never a stronger claim. Signing, loading,
# and hardware are separate stages.
set -euo pipefail

ARCH="${1:-arm64e}"
SDKROOT="${SDKROOT:-$(xcrun --sdk macosx --show-sdk-path 2>/dev/null || true)}"
KDKROOT="${KDKROOT:-/Library/Developer/KDKs/KDK_26.5.2_25F84.kdk}"

if [[ "$(uname -s)" != "Darwin" ]]; then
    echo "error: this script requires a macOS host with Xcode and a macOS SDK" >&2
    exit 1
fi
if [[ -z "${SDKROOT}" || ! -d "${SDKROOT}" ]]; then
    echo "error: SDKROOT does not name an existing directory: '${SDKROOT}'" >&2
    echo "set SDKROOT or run: xcodebuild -showsdks" >&2
    exit 1
fi
if [[ ! -d "${KDKROOT}" ]]; then
    echo "error: KDKROOT does not name an existing KDK: '${KDKROOT}'" >&2
    exit 1
fi

KDK_KERNEL="${KDKROOT}/System/Library/Kernels/kernel.release.vmapple"
if [[ ! -f "${KDK_KERNEL}" ]]; then
    echo "error: KDK kernel is missing: '${KDK_KERNEL}'" >&2
    exit 1
fi

KDK_XNU_VERSION="$(strings "${KDK_KERNEL}" | python3 -c \
    'import sys; lines=sys.stdin.read().splitlines(); print(next((line.split("root:", 1)[1].split("/", 1)[0] for line in lines if "Darwin Kernel Version" in line and "root:" in line), ""))')"
HOST_XNU_VERSION="$(uname -a | python3 -c \
    'import sys; line=sys.stdin.read(); print(line.split("root:", 1)[1].split("/", 1)[0] if "root:" in line else "")')"
if [[ -z "${KDK_XNU_VERSION}" || "${KDK_XNU_VERSION}" != "${HOST_XNU_VERSION}" ]]; then
    echo "error: KDK/host kernel mismatch" >&2
    echo "KDK:  ${KDK_XNU_VERSION}" >&2
    echo "Host: ${HOST_XNU_VERSION}" >&2
    exit 1
fi

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT_DIR="${ROOT}/build/sdk-${ARCH}"
OBJ_DIR="${OUT_DIR}/obj"
BUNDLE_DIR="${OUT_DIR}/HugeGpuKext.kext"
BUNDLE_BIN="${BUNDLE_DIR}/Contents/MacOS/HugeGpuKext"
mkdir -p "${OBJ_DIR}" "${BUNDLE_DIR}/Contents/MacOS"

# Real Gate A/B Kext sources. kext/shim is intentionally absent: this is the
# SDK build, not the mock-only shim build.
SOURCES=(
    kext/NvidiaGpuService.cpp
    kext/platform/KextStartupPlatform.cpp
    kext/platform/MmioRegion.cpp
    kext/platform/PciDevice.cpp
    kext/device/DeviceIdentity.cpp
    kext/device/IdentityRegisters.cpp
    kext/device/PciSnapshot.cpp
    kext/device/StartupController.cpp
    kext/device/StartupCleanup.cpp
    kext/device/SupportedDevices.cpp
    kext/diagnostics/DiagnosticAbiValidation.cpp
    kext/diagnostics/DiagnosticEventState.cpp
    kext/diagnostics/DiagnosticProtocol.cpp
    kext/diagnostics/DiagnosticSnapshot.cpp
    kext/diagnostics/DiagnosticUserClient.cpp
)

# Baseline from docs/05 section 6.2 plus the SDK header probe flags. SDK
# framework paths are -isystem so SDK-internal warnings do not fail -Werror;
# -Werror applies to project code only.
#
# Include order is load-bearing: the Kernel.framework Headers and PrivateHeaders
# MUST precede the user-space usr/include. If usr/include is searched first,
# <string.h> resolves to the user-space _strings.h and its ffs()/fls() clash
# with the kernel libkern.h declarations, and the kernel ptrauth macros
# (OS_PTRAUTH_SIGNED_PTR, XNU_PTRAUTH_SIGNED_FUNCTION_PTR) degrade to empty and
# fail to parse (observed on macos-26-arm64, macOS 26.5.2 / Xcode 26.6).
COMMON_FLAGS=(
    -arch "${ARCH}"
    -isysroot "${SDKROOT}"
    -nostdinc
    -std=gnu++17
    -mkernel
    -fapple-kext
    -fno-exceptions
    -fno-rtti
    -fno-stack-protector
    -fno-builtin
    -ffreestanding
    -fno-pic
    -fno-strict-aliasing
    -fconstant-cfstrings
    -fno-threadsafe-statics
    -fno-c++-static-destructors
    -DKERNEL -D__APPLE__ -D__KERNEL__ -DAPPLE
    -Wall -Wextra -Werror
    # IOPCIDevice is the intentional legacy IOKit Kext PCI API. The SDK marks
    # it deprecated in favor of the separate DriverKit PCIDriverKit API.
    -Wno-deprecated-declarations
    -O1
    -I"${ROOT}"
    -isystem "${SDKROOT}/System/Library/Frameworks/Kernel.framework/Headers"
    -isystem "${SDKROOT}/System/Library/Frameworks/Kernel.framework/PrivateHeaders"
    -isystem "${SDKROOT}/System/Library/Frameworks/IOKit.framework/Headers"
    -isystem "${SDKROOT}/usr/include"
)

echo "==> arch:      ${ARCH}"
echo "==> SDKROOT:   ${SDKROOT}"
echo "==> KDKROOT:   ${KDKROOT}"
echo "==> sdk:       $(xcrun --sdk macosx --show-sdk-version)"
echo "==> kdk xnu:   ${KDK_XNU_VERSION}"
echo "==> xcode:     $(xcodebuild -version | tr '\n' ' ')"
echo "==> output:    ${OUT_DIR}"

for src in "${SOURCES[@]}"; do
    obj="${OBJ_DIR}/$(basename "${src}" .cpp).o"
    echo "==> compile ${src}"
    clang++ "${COMMON_FLAGS[@]}" -c "${ROOT}/${src}" -o "${obj}"
    file "${obj}"
done

echo "==> link ${BUNDLE_BIN}"
# Link against the Kext C++ and Kext module support libraries exposed by the
# selected macOS SDK. Xcode 26.6 provides libkmodc++.a and libkmod.a; it does
# not provide libcplusplus.a. The link remains a development bundle probe: no
# signing, AuxKC generation, load, or hardware access is performed here.
clang++ \
    "${COMMON_FLAGS[@]}" \
    -nostdlib \
    -Wl,-kext \
    -lcc_kext \
    -lkmodc++ \
    -lkmod \
    "${OBJ_DIR}"/*.o \
    -o "${BUNDLE_BIN}"

echo "==> assemble bundle"
cp "${ROOT}/kext/Info.plist" "${BUNDLE_DIR}/Contents/Info.plist"

echo "==> static checks"
file "${BUNDLE_BIN}"
otool -hv "${BUNDLE_BIN}"
plutil -lint "${BUNDLE_DIR}/Contents/Info.plist"

# Machine-readable result. Status vocabulary: sdk-compiled (sources + link).
python3 - "${ARCH}" "${SDKROOT}" "${OUT_DIR}" <<'PY'
import json
import plistlib
import subprocess
import sys
from pathlib import Path

arch, sdkroot, out_dir = sys.argv[1], sys.argv[2], sys.argv[3]
out_dir = Path(out_dir)
bundle = out_dir / "HugeGpuKext.kext"
sw_vers = {}
for line in subprocess.run(
    ["sw_vers"], capture_output=True, text=True, check=True
).stdout.splitlines():
    key, _, value = line.partition(":")
    if _:
        sw_vers[key.strip()] = value.strip()
info_plist = bundle / "Contents" / "Info.plist"
with info_plist.open("rb") as stream:
    plist = plistlib.load(stream)
report = {
    "schema_version": 3,
    "tool": "hugegpu-kext-sdk-compile",
    "status": "sdk-compiled",
    "link": "verified",
    "host": {
        "macos_version": sw_vers.get("ProductVersion"),
        "host_build": sw_vers.get("BuildVersion"),
    },
    "sdk": {
        "path": sdkroot,
        "version": subprocess.run(
            ["xcrun", "--sdk", "macosx", "--show-sdk-version"],
            capture_output=True, text=True, check=True,
        ).stdout.strip(),
    },
    "architecture": arch,
    "kext_bundle": "HugeGpuKext.kext",
    "kext_binary": "HugeGpuKext.kext/Contents/MacOS/HugeGpuKext",
    "info_plist_kpi_versions": plist.get("OSBundleLibraries"),
    "kpi_version_status": "verified_against_matching_kdk_25F84",
    "evidence_level": "sdk-compiled-matching-kdk",
}
(out_dir / "kext-compile-result.json").write_text(
    json.dumps(report, indent=2, sort_keys=True) + "\n", encoding="utf-8"
)
print("==> result: sdk-compiled")
PY

echo "==> done: ${BUNDLE_DIR}"
