# Provenance and Licensing Manifest

Status: maintained in the same change as code. Records every external source
this project references, adapts, or derives logic from. The project itself is
licensed GPL-2.0-only (see `LICENSE`).

## 1. Project License

| Item | Value |
| --- | --- |
| License | GPL-2.0-only (GNU General Public License, version 2, June 1991) |
| SPDX identifier | `GPL-2.0-only` |
| License text | `LICENSE` |

All project source files carry an SPDX header. Kext, tests, tools, shim, build
scripts, and the CMake build are GPL-2.0-only unless a file records otherwise.

## 2. Reference Sources (Pinned Commits)

The reference snapshots are not vendored in this workspace. They are restored
from the pinned commit when deep per-file auditing is required. The exact files
and symbols each reference contributes are recorded in the owning plan.

| Source | Recorded commit | License | Role and referenced files |
| --- | --- | --- | --- |
| Linux Nouveau | `b643e495ae92e2aa75a54c557a756e02f049781d` | MIT (kernel fork files carry their own SPDX; Nouveau core is MIT) | GSP, MMU, FIFO, FB, BAR, instmem, sec2, falcon; see `docs/03` Section 8 and `docs/04` |
| Mesa NVK/NAK | `f56d52b26b2937b93a518e3346282e312cfb894f` | MIT | `g_nv_name_released.h` (device names, lines 359/361/363); see `kext/device/SupportedDevices.cpp` |
| NVIDIA open modules 610.57.04 | `e4a5faa2567f28c8eabe0ebb6422b6d0abcf37eb` | MIT (see `nvidia-open` per-file SPDX) | GSP boot/RPC, MMU, FIFO, bus/ram HAL, `extract-firmware-nouveau`; see `docs/03`, `docs/04` |
| XNU | `f6217f891ac0bb64f3d375211650a4c1ff8ca1ea` | Apple APSL (headers are API shapes only, not copied) | IOKit/libkern header shapes referenced by `kext/shim`; see `kext/shim/*` provenance comments |
| IOPCIFamily | `4822b27a36e2de70e231ecf2bf3021384fab6ec2` | Apple (reference only) | `IOPCIDevice.h` PCI config register shapes, `AppleSamplePCI` build layout; see `kext/shim/IOKit/pci/*` |
| envytools | `f102b82381f3f11cee113d16374c87091db039d9` | GPL-2.0+ | Research reference; no code currently imported |
| ZLUDA | `dcc8b0407591fd5bfad116294c7a39482084711e` | GPL-2.0 | CUDA compatibility research reference; see `docs/00` Section 10 |

### 2.1 Nouveau Source-Confirmation Rule

For this project, facts established by the pinned Nouveau snapshot are
`source-confirmed` once the owning plan names the exact file and symbol and the
snapshot has been restored and audited. This includes the Turing device,
native NVKM, GSP, MMU, FIFO, FB, BAR, instmem, SEC2, and Falcon source paths
listed in `docs/03` Section 8 and `docs/04`.

This source-confirmation rule applies to the source logic and data structures
in that pinned snapshot. It does not silently convert Linux integration
behavior into an Apple guarantee. Linux PCI ownership, DMA/IOMMU APIs, cache
coherency, interrupt delivery, firmware transport, synchronization, timeout,
and recovery behavior still require the corresponding XNU/KDK source audit or
target-hardware result before they become Darwin implementation assumptions.
Nouveau source-confirmed facts also remain distinct from `hardware-confirmed`
and `hardware-verified` observations on the selected Mac, enclosure, and GPU.

## 3. Shim Declaration Provenance

`kext/shim` is a project-written, mock-only, compile/link stand-in. It is not a
copy of Apple headers and never ships in a Kext. Each declaration records its
reference in an adjacent comment:

- `xnu/libkern/libkern/OSByteOrder.h` -> `kext/shim/libkern/OSByteOrder.h`
- `xnu/libkern/libkern/OSObject.h`, `xnu/libkern/c++/OSMetaClass.h` ->
  `kext/shim/libkern/OSObject.h`
- `xnu/iokit/IOKit/{IOService,IOWorkLoop,IOCommandGate,IOLib,IOMemoryDescriptor,IOTypes}.h` ->
  `kext/shim/IOKit/*`
- `iopcifamily/IOKit/pci/IOPCIDevice.h` -> `kext/shim/IOKit/pci/*`

These are recorded as unverified KDK API candidates pending the
`docs/05` Section 9 checklist; they are not claims about Apple API or ABI.

## 4. Device Table Provenance

`kext/device/SupportedDevices.cpp` records each entry source:

- `0x1e82` GeForce RTX 2080 -> `mesa-nouveau/.../g_nv_name_released.h:359`
- `0x1e87` GeForce RTX 2080 -> `mesa-nouveau/.../g_nv_name_released.h:361`
- `0x1e90` GeForce RTX 2080 -> `mesa-nouveau/.../g_nv_name_released.h:363`

All entries carry `hardwareVerified = false` until Gate B captures the actual
board's subsystem IDs.

## 5. Firmware

Firmware is kept separate from source-code licensing. No firmware blob is
vendored. Any future blob requires its own provenance record and redistribution
terms per `docs/03` Sections 8, 9, and 12 before use.

## 6. Import/Adaptation Policy

Before copying or adapting logic, this manifest and the owning plan record:
repository, commit, file, symbol, and license. No code is imported without
that record. `docs/README.md` Section 8 item 7 tracks the remaining dedicated
provenance, security, compatibility, and release documentation.

## 7. Audit Status

- Project SPDX headers: applied across `kext/`, `shared/`, `tests/`, `tools/`,
  `scripts/`, and `CMakeLists.txt`.
- Reference tree restoration: not vendored; restore from recorded commits.
- Firmware blobs: none present.
- Trademarks: vendor names appear only in factual device/product references,
  never implying endorsement.
