# KDK Configuration and Platform Bring-Up

## Part 6: Target Platform Configuration for macOS 26 and RTX 2080

Status: plan written; target configuration selected and documented; build deferred

This document selects and records the concrete KDK target so that Gate A/B can
move from host-tested to compiled on a macOS host. It also maps the portable
`StartupController` and `StartupPlatform` interfaces to KDK-specific IOKit
operations. It does not authorize any personality, PCI ID match, or hardware
access before the stated preconditions are met.

## 1. Target Configuration Decision

Decision: use the first official release line of macOS 26 and the KDK that
matches its exact build.

| Item | Selected value | Status |
| --- | --- | --- |
| macOS version | macOS 26.0 (Tahoe), first official release line | Selected |
| macOS build | `25A354` (reported GA); KDK published for `25A353` | Exact installed build TBD via `sw_vers -buildVersion` |
| KDK | `Kernel Debug Kit 26 build 25A353` | Available (see Section 2) |
| Deployment constraint | Kext links into AuxKC; must match the exact installed kernel build | Hard rule |
| Host Mac | One Apple Silicon Mac | TBD, to be recorded |
| GPU | NVIDIA GeForce RTX 2080, TU104 | Device IDs source-confirmed (Section 3) |
| Enclosure | Thunderbolt PCIe enclosure | TBD, to be recorded |
| Signing | Deferred for bring-up; not a current blocker | Decision (Section 7) |
| KPI versions in `Info.plist` | TBD from the installed KDK | Current `8.0.0` is a stale placeholder |

Rationale for the first official release:

- The first GA of a major macOS line has the longest supported deployment
  window and the widest compatibility for development.
- The matching KDK is confirmed available.
- Later 26.x point releases (26.1-26.7) each have their own KDK; the plan can
  move to a point release later only by changing both macOS build and KDK
  together.

## 2. KDK Availability Evidence

Verified on 2026-08-10 from the community archive of Apple KDK DMGs:

- `https://github.com/dortania/KdkSupportPkg/releases` lists, among others:
  - `25A353` `Kernel Debug Kit 26 build 25A353` (macOS 26.0 release build)
  - `25A5279m` `Kernel Debug Kit 26.0 build 25A5279m`
  - `25A5349a` `Kernel Debug Kit 26 build 25A5349a`
  - `25B5042k` / `25B5057f` / `25B5062e` (macOS 26.1)
  - Through `25G5065a` `Kernel Debug Kit 26.6 build 25G5065a`
- The full macOS 26 KDK line therefore exists. Earlier Apple Developer Forums
  reports that macOS 26.0 betas after the first build and macOS 26.1 lacked a
  KDK (`developer.apple.com/forums/thread/794696`, `.../thread/808687`) no
  longer reflect current availability and are recorded here only as historical
  context.

The authoritative source for the final selection is the Apple Developer
downloads page for the exact installed build. The mirror above is used for
availability confirmation only; the official KDK should be installed from
Apple when the target Mac is selected.

Match rule:

1. On the target Mac, run `sw_vers -buildVersion` and record the exact build.
2. Install the KDK whose build string equals that value.
3. Confirm `kmutil` recognizes the installed KDK before compiling.

## 3. GPU Identity

RTX 2080 is TU104 (chipset `0x164`, already supported by `TuringChipset::Tu104`).

PCI device IDs source-confirmed in the pinned Mesa NVIDIA released-name table:

`mesa-nouveau/src/nouveau/headers/nvidia/g_nv_name_released.h`:
- `:359` `0x1E82` GeForce RTX 2080
- `:361` `0x1E87` GeForce RTX 2080
- `:363` `0x1E90` GeForce RTX 2080

Subsystem vendor/device IDs are board-specific and must be captured from the
actual card at Gate B by the PCI snapshot path. No subsystem value is guessed
here.

These three device IDs are implemented in `kext/device/SupportedDevices.*` with
the source reference above and `hardwareVerified = false`. The `Bar0Identity`
snapshot validator rejects any PCI device ID not present in this table.

## 4. Preconditions

- Gate A/B portable core is host-tested and mock-tested (current state).
- One Apple Silicon Mac is selected and its exact macOS build recorded.
- The matching KDK is installed and recognized by `kmutil`.
- The RTX 2080 card's PCI device ID and subsystem ID are captured and match an
  approved supported-device table entry.
- `kext/Info.plist` KPI version strings are replaced with values read from the
  installed KDK.
- The target Mac is configured for Reduced Security with kernel extensions
  enabled (Section 7).

## 5. Fixed Safety Boundary

- No personality is enabled until the supported-device table entry is approved
  and the KPI versions are confirmed.
- No PCI command mutation is implemented until the KDK command/status access
  path is audited (Section 9).
- Gate A/B rules from `docs/01-kext-skeleton-and-startup.md` apply unchanged:
  Bus Master stays disabled, BAR0 is the only mapping, only `BOOT0`/`BOOT1` are
  read, no DMA, interrupt, firmware, GPU VM, FIFO, or engine work.

## 6. KDK Build Configuration

### 6.1 Tooling

- Build on a macOS host with Xcode installed.
- Recommended: an Xcode project using `WRAPPER_EXTENSION = kext` and
  `SDKROOT` pointing at the KDK, following the layout of the pinned
  `iopcifamily/AppleSamplePCI` and `xnu/libkern/kmod/libkmod.xcodeproj`.
- `ARCHS = arm64` for Apple Silicon.
- The Linux `CMakeLists.txt` in this workspace builds the portable host core
  and, with `HUGEGPU_BUILD_KEXT_SHIM=ON`, compiles the real IOKit-coupled Kext
  sources against the mock-only shim under `kext/shim` for host/mock testing.
  It must not be reused as the KDK build system; the KDK build uses the real
  headers.

### 6.2 Compiler and linker flags

Baseline flags to verify against the selected KDK's compiler:

```text
-mkernel
-fno-exceptions
-fno-rtti
-fno-stack-protector
-fno-builtin
-ffreestanding
-fno-pic
-fno-strict-aliasing
-fconstant-cfstrings
-DKERNEL
-D__APPLE__
-D__KERNEL__
-std=gnu++17
```

Link against `-lkmodc++ -lkmod`. Each flag is confirmed against the KDK before
adoption; the list is a baseline, not a substitute for verification.

### 6.3 Info.plist

- `OSBundleLibraries` KPI versions must be replaced with the values the
  installed KDK reports. The current `8.0.0` values in `kext/Info.plist` are
  stale placeholders.
- The target configuration keys added in this change are documented in
  `kext/Info.plist` and mirrored in `kext/README.md`.

## 7. Signing Policy (Deferred)

Bring-up does not block on signing. Source basis:

- Apple Platform Security, "Securely extending the kernel in macOS"
  (`support.apple.com/guide/security/securely-extending-the-kernel-sec8e454101b/web`):
  if System Integrity Protection is off, the kext signature is not enforced
  during AuxKC generation. Permissive Security (reachable only from recoveryOS
  command-line tools such as `csrutil`) is required to turn SIP off on Apple
  silicon.
- Reduced Security remains required to enable third-party kexts at all, and the
  kext must still be merged into the Auxiliary Kernel Collection (AuxKC) and
  requires a restart.

Consequences:

- For early lifecycle bring-up, an unsigned development kext can be tested with
  SIP disabled under Permissive Security. This is the deferred-signing path.
- A properly signed kext with SIP enabled remains the final distribution goal
  and is deferred, not abandoned.
- Kernel-extension signing certificates and the
  `com.apple.developer.kernel.extension-security` entitlement are recorded as
  later requirements to be verified against the selected macOS 26 release.

## 8. `StartupPlatform` KDK Adapter

The target adapter implements `StartupPlatform` from
`kext/device/StartupController.h` for IOKit. Mapping:

| Interface | KDK implementation to verify |
| --- | --- |
| `startSuperclass` / `stopSuperclass` | `IOService::start` / `IOService::stop` |
| `validateProvider` / `openProvider` / `closeProvider` | `OSDynamicCast(IOPCIDevice, provider)`, `IOPCIDevice::open` / `close` |
| `createWorkLoop` / `releaseWorkLoop` | `IOWorkLoop::workLoop()` and release; `OSPtr` vs raw pointer per KDK |
| `attachCommandGate` / `removeCommandGate` | `IOCommandGate::commandGate()`, `IOWorkLoop::addEventSource` / `removeEventSource` |
| `disableBusMaster` / `verifyBusMasterDisabled` | Config read/write path per Section 26.3 audit; read-back required |
| `capturePciSnapshot` | `IOPCIDevice::configRead*` for the bounded fields |
| `enableMemorySpace` | `setMemoryEnable(true)` with independent read-back; report whether this driver changed the bit |
| `mapBar0` / `unmapBar0` | `getDeviceMemoryWithRegister(kIOPCIConfigBaseAddress0)` and the KDK mapping path |
| `readIdentity` | `MmioRegion::read32` with `Bar0Mapped` allowlist |
| `publishDiagnosticSnapshot` / `releaseDiagnosticSnapshot` | `DiagnosticSnapshotStore` + immutable snapshot publication |
| `registerService` / `withdrawService` | `IOService::registerService` and termination handshake |

The controller remains the sole owner of state transitions, ownership ledger,
and cleanup order. The adapter performs no policy decisions.

The adapter is implemented in `kext/platform/KextStartupPlatform.*` and is
wired into `NvidiaGpuService`, which now drives `StartupController` instead of
performing IOKit calls itself. Its LifecycleOnly operations
(start/stop superclass, provider validation and open, work-loop and command-gate
creation, snapshot publish, service registration, and their reverse cleanup)
are implemented concretely. The PCI command-mutation, BAR0 mapping, and
identity operations stay fail-closed until each audit item in Section 9 is
resolved. On the Linux host the real adapter, service, and platform wrapper
sources are compiled against the mock-only IOKit shim under `kext/shim`
(`hugegpu_kext_shimmed` target) and are host/mock-tested; this is not a KDK
build and the shim never enters the target Kext.

## 9. KDK API Verification Checklist

Each item is verified against the installed KDK headers before code that uses
it is accepted:

- `IOWorkLoop` and `IOCommandGate` ownership and action ABI.
- `IOPCIDevice` configuration read/write widths and offset constants.
- `setBusMasterEnable()` versus `setBusLeadEnable()` availability.
- Command offset `0x04` write width and status W1C interaction (per
  `docs/01-kext-skeleton-and-startup.md` Section 26.3).
- `getDeviceMemoryWithRegister`, the BAR0 mapping call, and MMIO cache policy.
- `OSReadLittleInt32` / `OSSynchronizeIO` on arm64.
- `IOUserClient::externalMethod` marshalling boundary.

## 10. Tests and Diagnostics

- Host and mock Gate A/B tests must remain green after adapter changes. The
  suite is 23 targets, including `NvidiaGpuServiceTests`, `PciDeviceTests`, and
  `MmioRegionTests`, which compile and run the real Kext IOKit-coupled sources
  against the mock-only `kext/shim`.
- The three hardware tools keep a deferred status on this Linux host but now
  implement a bounded CLI, a stable JSON result schema, and a
  `DiagnosticTransport` abstraction. On macOS a KDK `IokitDiagnosticTransport`
  is the only missing piece.
- A result from `hugegpu_kext_shimmed` is reported only as host/mock-tested.
  A KDK build is reported only as `compiled`; no runtime or hardware claim is
  implied.

## 11. Acceptance Criteria

The KDK bring-up passes only when:

- The exact macOS build and matching KDK are recorded and `kmutil` recognizes
  the KDK.
- `kext/Info.plist` KPI versions match the KDK.
- The Gate A/B Kext compiles for arm64 with warnings as errors except recorded
  KDK exceptions.
- `StartupPlatform` KDK adapter passes the KDK API verification checklist.
- The development `LifecycleOnly` personality starts, and the diagnostic
  protocol (version / snapshot / driver-state / health) returns valid responses.
- The reported result uses exactly one of `compiled`, `KextLifecycleReady`,
  `PciAccessReady`, `PciIdentityReady`; never a stronger claim.

## 12. Deferred Test Record

```text
Test status: deferred
Command: xcodebuild target for the selected KDK; exact command to be recorded
Required host: the selected Apple Silicon Mac with exact build recorded
Required OS/KDK: macOS 26.0 exact build and matching KDK
Required enclosure/GPU: Thunderbolt enclosure and RTX 2080 with captured PCI IDs
Kext mode: LifecycleOnly first
Reason deferred: no macOS host or installed KDK in the current Linux workspace
Expected success: Gate A acceptance on the recorded configuration
Unverified risks: KDK ABI, signing/security boot config, provider ownership,
  PCI command/status write behavior, BAR0 mapping policy
```

## 13. Evidence Gaps

- Exact installed macOS build on the target Mac.
- KPI version strings from the installed KDK.
- RTX 2080 subsystem ID and BOOT0 values from the actual card.
- Whether the enclosure exposes the GPU with a usable BAR0 and no competing
  owner.
- Exact signing and entitlement requirements for the selected macOS 26 release.
- Behavior of the selected KDK for each item in Section 9.
