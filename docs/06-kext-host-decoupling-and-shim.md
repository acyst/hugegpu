# Kext Host Decoupling and Mock-Only IOKit Shim

## Part 7: Host-Testable Kext Development on a Non-macOS Workspace

Status: decision recorded; P0-P3 implemented and host/mock-tested; matching-KDK
arm64e bundle compile/link passed; Kext signing/load and hardware execution
deferred

This document records the decision to advance the Kext implementation while KDK
load/run validation remains unavailable. It defines the two-layer
decoupling, the ownership boundaries, the evidence classification, the static
discipline, the migration and rollback impact, and the first actions a macOS
host must take to close the gap. It is both the implementation plan for the
decoupling work and the architecture decision record required by `AGENTS.md`
Section 2.

## 1. Decision

Temporarily decouple Kext implementation work from KDK load/run validation:

- Keep every IOKit touchpoint behind exactly one adapter class
  (`KextStartupPlatform`), so that `StartupController`, `NvidiaGpuService`, and
  all pure logic never reference IOKit types.
- Compile the real IOKit-coupled Kext sources against a mock-only IOKit shim
  under `kext/shim`, so the actual production classes are built and mock-tested
  before a macOS host exists.
- Treat the shim as a compile/link stand-in only. It never enters the target
  Kext, and every shim declaration remains an unverified KDK API candidate
  recorded in `docs/05` Section 9.

This is an implementation-ordering decision. It does not authorize a Kext load
or any hardware access, and it does not change Gate A/B acceptance. A separate
compile-only probe is now authorized and recorded in `docs/05`.

## 2. Problem Statement

Before the current macOS host was available, the Kext IOKit-coupled sources
could only compile against the mock shim. The active KDK `25F84` now matches
the current macOS 26.5.2 host. The arm64e bundle link passes, but signing,
staging, load, and hardware acceptance remain separate gates.

## 3. Two-Layer Decoupling

The approach separates the interface from the build environment:

1. Interface seam: `StartupPlatform` (`kext/device/StartupController.h`) is a
   pure interface with no IOKit types. The controller owns state transitions,
   the ownership ledger, first-error preservation, and dependency-aware reverse
   cleanup. The service delegates every lifecycle method to the controller. See
   `docs/01-kext-skeleton-and-startup.md` Section 7.
2. Compile seam: `kext/shim` provides KDK-shaped minimal mock headers so the
   same production sources compile with `-Werror`. Host mock tests then
   run the real classes, not parallel reimplementations.

The compile seam is what makes the interface seam testable: without it, the
adapter would exist but could never be compiled or run here.

## 4. Ownership and Layering Boundaries

| Component | Location | Responsibility |
| --- | --- | --- |
| `StartupController` | `kext/device/` | Sole owner of state transitions, ownership ledger, cleanup order; no IOKit types |
| `KextStartupPlatform` | `kext/platform/` | The only IOKit-touching `StartupPlatform` implementation |
| `NvidiaGpuService` | `kext/` | Constructs adapter and controller; delegates every lifecycle method |
| `PciDevice`, `MmioRegion` | `kext/platform/` | Provider and BAR wrappers; default constructor plus `setProvider` for late binding |
| `kext/shim` | `kext/shim/` | Mock-only compile/link stand-in; never part of the target Kext |

`KextStartupPlatform` implements the `LifecycleOnly` operations concretely
(superclass balancing, provider validation and open, work-loop and command-gate
creation, snapshot publication, service registration, and their reverse
cleanup). The PCI command-mutation, BAR0 mapping, and identity operations stay
fail-closed (`kdkOperationUnavailable`) until each audit item in `docs/01`
Section 26.3 and `docs/05` Section 9 is resolved. The `LifecycleOnly` path never
reaches them.

The controller remains the sole owner of policy and cleanup order; the adapter
performs no policy decisions.

## 5. Evidence Classification

Per `AGENTS.md` Section 3, every design fact in the decoupling work is
classified:

- Source-confirmed: the interface and adapter design follows
  `docs/01-kext-skeleton-and-startup.md` Section 7; each shim declaration maps
  to a pinned source reference such as `xnu/iokit/IOKit/IOService.h`,
  `iopcifamily/IOKit/pci/IOPCIDevice.h`, and
  `xnu/libkern/libkern/OSByteOrder.h` at the commit recorded in
  `docs/00-scope-and-architecture.md` Section 13. The reference snapshots are
  not vendored in the workspace; the shim declarations are recorded as
  unverified KDK API candidates rather than copied declarations.
- Unverified: every shim declaration is a KDK API candidate pending the
  `docs/05` Section 9 checklist; PCI command-register read/write behavior is
  pending the `docs/01` Section 26.3 audit. No unverified fact is encoded as a
  register write, mask, polling condition, or lifecycle assumption.
- No hardware-confirmed claim is made. Shim and mock-test results are reported
  as host/mock-tested; the real SDK probe is reported as `compiled` only, never
  hardware-verified or functional against a real device.

## 6. Static Discipline

The following checks must remain clean in every change:

- Kext production sources contain no DMA, interrupt, or PCI mutation API
  (`IODMACommand`, `IOInterrupt`, `setMemoryEnable`, `setBusMaster`,
  `setBusLead`, `reset(`).
- Kext and test source lines stay at or below 100 columns.
- The shimmed library and mock tests build with warnings as errors,
  `-fno-exceptions`, and `-fno-rtti`.
- Shim factory hooks (`IOWorkLoop::workLoop`, `IOCommandGate::commandGate`) are
  the only mock-only global state and are reset after each injected test.
- Wording discipline: a result from `hugegpu_kext_shimmed` is reported only as
  host/mock-tested; a KDK build is reported only as `compiled`; no runtime or
  hardware claim is implied.

## 7. Implemented Scope

- P0: `NvidiaGpuService` now drives `StartupController` through
  `KextStartupPlatform`; `PciDevice` gained a default constructor and
  `setProvider`.
- P1: `kext/shim` with minimal IOKit, IOPCIFamily, and libkern headers plus
  `Shim.cpp` factory hooks; CMake option `HUGEGPU_BUILD_KEXT_SHIM` (default ON)
  and the `hugegpu_kext_shimmed` static library.
- P1.5: shim macro expansion aligned with the real
  `libkern/c++/OSMetaClass.h`; `StartupController` and
  `KextStartupPlatform` are default-constructible for the real IOKit primary
  constructor; `NvidiaGpuService` uses `OSDefineMetaClassAndStructors`.
- P1.6: CMake option `HUGEGPU_BUILD_KEXT_KDK_PROBE` (default OFF) and
  `hugegpu_kext_kdk_probe`, plus the matching-KDK bundle script, which compiled
  all 15 Gate A/B production sources for arm64e with `-mkernel` against the
  real SDK headers on 2026-08-11.
- P2: mock tests `tests/mock/NvidiaGpuServiceTests.cpp`,
  `tests/mock/PciDeviceTests.cpp`, `tests/mock/MmioRegionTests.cpp`, and
  `tests/mock/DiagnosticUserClientTests.cpp` over the real sources, detailed in
  `docs/01-kext-skeleton-and-startup.md` Section 20.8 and
  `docs/07-gate-a-deployment-and-signing.md` Section 7.1.
- The suite is 25 CTest targets, all passing in three variants: Debug host,
  Release, and ASan+UBSan.

The mock testing caught a real defect: the shim's `OSDynamicCast` compared
string-literal pointers, which is not guaranteed to hold under optimization or
sanitizer builds. It was replaced with integer `ShimClassTag` comparisons, and
the shim macro form matches the real `xnu` macro shape.

## 8. What Remains KDK-Locked

The following cannot be validated on this host and are explicitly out of scope
for this document:

- KDK linking and KPI/runtime compatibility beyond the compile probe.
- Kext load, service match, and AuxKC generation.
- Real work-loop and command-gate concurrency and ownership semantics.
- PCI configuration space and MMIO hardware behavior (Gate A/B on target
  hardware).
- Hardware equivalence of shim semantics with real `xnu` class behavior.

The real SDK arm64e `-mkernel` compile probe closes compile-time header shape
coverage. It does not close KDK linking, AuxKC generation, Kext loading, or
hardware behavior.

## 9. Risks and Mitigations

| Risk | Mitigation |
| --- | --- |
| Shim and real header drift | Pinned local references; real SDK compile plus shim macro alignment is an explicit Gate A acceptance item |
| False green (host pass does not mean device ready) | Wording discipline and `docs/deferred-tests-gate-ab.md` |
| Shim semantics differ from real `xnu` behavior | Documented per-declaration; KDK build verifies |
| Maintenance burden of the shim surface | Surface minimized to one adapter's needs; new declarations require a pinned reference first |
| Mock-only factory hooks add global state | Hooks live only in shim builds and are restored after each test |

## 10. Migration and Rollback Impact

Migration to a KDK host:

- Compile the same sources against the real SDK/KDK environment using
  `hugegpu_kext_kdk_probe`. The probe is compile-only; a matching macOS build
  is still required before link/load validation.
- Resolve each fail-closed operation in `KextStartupPlatform` only after the
  `docs/01` Section 26.3 and `docs/05` Section 9 audits pass.

Rollback:

- Remove `kext/shim` and the `HUGEGPU_BUILD_KEXT_SHIM` option. Production Kext
  sources are unchanged. The mock tests that depend on the shim
  (`NvidiaGpuServiceTests`, `PciDeviceTests`, `MmioRegionTests`,
  `DiagnosticUserClientTests`) are removed with it.
- No shipped ABI or hardware behavior depends on the shim, so rollback carries
  no device or compatibility risk.

The primary migration risk is API drift between the shim and the real headers;
the real SDK compile probe closes compile-time drift, while link/load and
runtime behavior remain open.

## 11. KDK First Actions

When a macOS host with the recorded KDK is available:

1. Re-run `hugegpu_kext_kdk_probe`, then diff every shim declaration against the installed KDK headers using the
   `docs/05` Section 9 checklist.
2. Resolve the fail-closed PCI command-mutation, BAR0 mapping, and identity
   operations in `KextStartupPlatform` after the `docs/01` Section 26.3 audit.
3. Set the KPI versions in `kext/Info.plist` from the installed KDK.
4. Build for arm64e with warnings as errors and record the result as
   `compiled`.
5. Proceed to Gate A then Gate B on target hardware per
   `docs/01-kext-skeleton-and-startup.md` Section 21.

## 12. Acceptance Criteria for This Scope

This scope is complete only when all of the following hold:

- All three build variants pass the 25 CTest targets.
- Static red lines in Section 6 are clean.
- Wording discipline is verified: no shim or mock result is described as
  `compiled`, hardware-verified, or functional against a real device.
- The decision, migration, and rollback impact are recorded in this document,
  satisfying `AGENTS.md` Section 2.

## 13. File Inventory

- `kext/shim/`: mock-only IOKit, IOPCIFamily, and libkern headers and
  `Shim.cpp`.
- `kext/platform/KextStartupPlatform.*`: the KDK adapter.
- `kext/NvidiaGpuService.*`: service driving the controller.
- `kext/platform/PciDevice.*`, `kext/platform/MmioRegion.*`: wrappers included
  in the shimmed build.
- `tests/mock/ShimFakes.h`, `tests/mock/NvidiaGpuServiceTests.cpp`,
  `tests/mock/PciDeviceTests.cpp`, `tests/mock/MmioRegionTests.cpp`,
  `tests/mock/DiagnosticUserClientTests.cpp`.
- `kext/diagnostics/DiagnosticUserClient.*`, `kext/shim/IOKit/IOUserClient.h`.
- `CMakeLists.txt`: `HUGEGPU_BUILD_KEXT_SHIM`, `hugegpu_kext_shimmed`, and
  `HUGEGPU_BUILD_KEXT_KDK_PROBE`/`hugegpu_kext_kdk_probe`.
- `scripts/compile-kext-sdk.sh`: matching-KDK arm64e bundle compile/link.

## 14. Related Documents

- `docs/01-kext-skeleton-and-startup.md` Sections 7 and 20.8.
- `docs/05-kdk-configuration-and-platform-bringup.md` Sections 8, 9, and 10.
- `docs/deferred-tests-gate-ab.md`.
- `AGENTS.md` Sections 2, 3, 4, and 5.
