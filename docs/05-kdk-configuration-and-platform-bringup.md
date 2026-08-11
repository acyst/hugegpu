# KDK Configuration and Platform Bring-Up

## Part 6: Target Platform Configuration for macOS 26 and RTX 2080

Status: target KDK 26.5.2 (`25F84`) installed and verified on 2026-08-11;
current host and KDK match. The Kext remains lifecycle/load deferred because
the compile probe is not a linked Kext and signing, personality, PCI ownership,
and target hardware prerequisites remain open.

This document selects and records the concrete KDK target so that Gate A/B can
move from host-tested to compiled on a macOS host. It also maps the portable
`StartupController` and `StartupPlatform` interfaces to KDK-specific IOKit
operations. It does not authorize any personality, PCI ID match, or hardware
access before the stated preconditions are met.

## 1. Target Configuration Decision

Decision: target the current host, macOS 26.5.2, and use the KDK that matches
its exact build.

| Item | Selected value | Status |
| --- | --- | --- |
| macOS version | macOS 26.5.2 (Tahoe) | Selected; current host |
| macOS build (target) | `25F84` (Darwin 25.5.0) | Selected; matches the running host |
| macOS build (current host) | `25F84` (Darwin 25.5.0) | Recorded 2026-08-11; host/KDK match |
| KDK | `Kernel Debug Kit 26.5.2 build 25F84` | Installed 2026-08-11 at `/Library/Developer/KDKs/KDK_26.5.2_25F84.kdk` (see Section 2.3) |
| Deployment constraint | Kext links into AuxKC; must match the exact installed kernel build | Hard rule; satisfied for the current host |
| Host Mac | Apple Silicon arm64 host | Current dev machine recorded; target hardware still TBD |
| GPU | NVIDIA GeForce RTX 2080, TU104 | Device IDs source-confirmed (Section 3); subsystem IDs still TBD at Gate B |
| Enclosure | Thunderbolt PCIe enclosure | TBD, to be recorded |
| Signing | Deferred for bring-up; not a current blocker | Decision (Section 7) |
| KPI versions in `Info.plist` | `8.0.0` for `com.apple.kpi.iokit` and `com.apple.kpi.libkern` | Verified 2026-08-11 against `IOPCIFamily.kext` in KDK_26.5.2_25F84; matches the long-standing IOKit KPI compatibility version |

Rationale for the first official release:

- The current host is the selected deployment target, so its exact build and
  matching KDK are recorded together.
- The matching KDK is confirmed available and now installed.
- Any future macOS point-release change must update the target build and KDK
  together; the AuxKC exact-build rule remains unchanged.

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

### 2.1 KDK 25A353 Historical Installation Record (2026-08-11)

The original plan KDK was downloaded, verified, and installed before the target
was moved to the matching current host build. It remains installed for
historical/reproducibility purposes but is not the active target KDK.

| Field | Value |
| --- | --- |
| Source URL | `https://github.com/dortania/KdkSupportPkg/releases/download/25A353/Kernel_Debug_Kit_26_build_25A353.dmg` |
| Asset name | `Kernel_Debug_Kit_26_build_25A353.dmg` |
| Asset size | 947,857,380 bytes (~905 MiB) |
| Expected SHA256 | `b37a43c861f7d22235b0ae8279f040a7731290c25d2d85f5c423a0d1fc96e0b3` (from `SHA256SUM` in the same release) |
| Actual SHA256 | `b37a43c861f7d22235b0ae8279f040a7731290c25d2d85f5c423a0d1fc96e0b3` |
| Install command | `sudo installer -pkg "/Volumes/Kernel Debug Kit/KernelDebugKit.pkg" -target /` |
| Install path | `/Library/Developer/KDKs/KDK_26.0_25A353.kdk` |
| Kernel binary | `System/Library/Kernels/kernel.release.vmapple` (Mach-O 64-bit arm64e) |
| Kernel version string | `Darwin Kernel Version 25.0.0: Mon Aug 25 21:17:21 PDT 2025; root:xnu-12377.1.9~3/RELEASE_ARM64_VMAPPLE` |
| `System.kext/version.plist` | `CFBundleVersion = 25.0.0`, `ProjectName = xnu`, `SourceVersion = 12377001009000000` |

Verified KDK contents used by the project plan:

- `System/Library/Frameworks/Kernel.framework/Versions/A/Headers/platform/sptm`
  (SPTM private headers; the public IOKit/libkern headers remain in the
  selected SDK's `Kernel.framework/Headers`, not the KDK).
- `System/Library/KernelSupport/libVMAPPLE.os.RELEASE.a` and
  `libVMAPPLE.os.DEVELOPMENT.a` (platform support libraries for the vmapple
  target; other SoCs have their own `libT*.os.*.a`).
- `System/Library/Kernels/kernel.release.vmapple` plus matching `dSYM` and
  `development` / `kasan` variants.
- `System/Library/Extensions/` with reference kexts whose `OSBundleLibraries`
  are used as the KPI compatibility-version source (Section 6.3).

`kmutil` recognizes the installed KDK directories. The running kernel reports
`com.apple.kpi.*` version `25.5.0` via `kmutil showloaded`, matching the active
KDK target described below.

### 2.2 KDK 25F84 Installation Record (2026-08-11)

Downloaded, verified, and installed for the current host:

| Field | Value |
| --- | --- |
| Release page | `https://github.com/dortania/KdkSupportPkg/releases/tag/25F84` |
| Source URL | `https://github.com/dortania/KdkSupportPkg/releases/download/25F84/Kernel_Debug_Kit_26.5.2_build_25F84.dmg` |
| Asset name | `Kernel_Debug_Kit_26.5.2_build_25F84.dmg` |
| Expected SHA256 | `faef4393becf65c88a2791770904909babf1826d23d2ea478bf878a6417851ab` |
| Actual SHA256 | `faef4393becf65c88a2791770904909babf1826d23d2ea478bf878a6417851ab` |
| Install command | `sudo installer -pkg "/Volumes/Kernel Debug Kit/KernelDebugKit.pkg" -target /` |
| Install path | `/Library/Developer/KDKs/KDK_26.5.2_25F84.kdk` |
| Kernel binary | `System/Library/Kernels/kernel.release.vmapple` (Mach-O 64-bit arm64e) |
| Kernel version string | `Darwin Kernel Version 25.5.0: Tue Jun 9 22:26:00 PDT 2026; root:xnu-12377.121.10~1/RELEASE_ARM64_VMAPPLE` |
| Running host | `sw_vers`: macOS 26.5.2, build `25F84`; `uname`: same xnu-12377.121.10~1 |

The KDK kernel version, `uname -a`, and `sw_vers -buildVersion` match. This
closes the exact host/KDK version mismatch for compile/load preparation. It
does not authorize loading: Reduced Security, signing, personality approval,
provider ownership, and hardware Gate A/B acceptance remain separate gates.

### 2.3 KPI Compatibility-Version Evidence

The KDK ships no separate "KPI version manifest"; the canonical source is the
set of `OSBundleLibraries` entries in shipped kexts. Surveying all
`Info.plist` files under `KDK_26.5.2_25F84.kdk/System/Library/Extensions/`, the
IOKit KPI compatibility version used by long-standing kexts is `8.0`
(equivalent to `8.0.0`). `IOPCIFamily.kext` — the closest analog for a kext
of this project's scope — uses:

```text
"com.apple.kpi.iokit"    => "8.0"
"com.apple.kpi.libkern"  => "8.0"
"com.apple.kpi.mach"     => "8.0"
"com.apple.kpi.private"  => "8.0"
"com.apple.kpi.unsupported" => "8.0"
```

`AGXG16X.kext` (modern M4 GPU driver) uses the same `8.0` for every KPI
entry. The value `8.0` is the minimum Darwin 8 (macOS 10.2) compatibility
version for the stable IOKit KPI surface; it is not a stale placeholder. The
project `kext/Info.plist` keeps `8.0.0` (same parsed value) and records
`HugeGpuKpiVersionStatus = VerifiedAgainstKdk26.5.2_25F84` plus
`HugeGpuKpiVersionSource = Matches IOPCIFamily.kext OSBundleLibraries in
KDK_26.5.2_25F84`.

Match rule:

1. On the target Mac, run `sw_vers -buildVersion` and record the exact build.
2. Install the KDK whose build string equals that value.
3. Confirm `kmutil` recognizes the installed KDK before compiling.
4. Read KPI versions from a kext in the installed KDK that has a comparable
   symbol surface; record the source kext path in `Info.plist`.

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
  Status: current dev host is macOS 26.5.2 build `25F84` (Darwin 25.5.0).
- The matching KDK is installed and recognized by `kmutil`.
  Status: active KDK `25F84` installed 2026-08-11 at
  `/Library/Developer/KDKs/KDK_26.5.2_25F84.kdk`; SHA256 verified (Section 2.2).
- The Kext compile/link architecture matches the Apple Silicon KDK support
  libraries.
  Status: `arm64e` bundle link passed; `libkmodc++`/`libkmod` expose
  `arm64e.kernel`, while an `arm64` link ignores those libraries.
- The RTX 2080 card's PCI device ID and subsystem ID are captured and match an
  approved supported-device table entry.
  Status: still TBD at Gate B; no hardware captured yet.
- `kext/Info.plist` KPI version strings are replaced with values read from the
  installed KDK.
  Status: `8.0.0` verified 2026-08-11 against `IOPCIFamily.kext` in
  KDK_26.5.2_25F84; `HugeGpuKpiVersionStatus` now
  `VerifiedAgainstKdk26.5.2_25F84` (Section 2.3).
- The target Mac is configured for Reduced Security with kernel extensions
  enabled (Section 7).
  Status: not verified; current host is selected, but boot security state still
  requires an explicit target diagnostic.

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
- `ARCHS = arm64e` for Apple Silicon. Confirmed 2026-08-11: the matching-KDK
  script and the arm64e Kext bundle link pass only with `arm64e`; an `arm64`
  link ignores `libkmodc++`/`libkmod`.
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

Link against `-lcc_kext -lkmodc++ -lkmod`. Confirmed 2026-08-11 on Xcode 26.6
for the arm64e bundle link: `-lcc_kext` provides the Kext C++ runtime, and
`libkmodc++`/`libkmod` expose the `arm64e.kernel` support; Xcode 26.6 does not
provide `libcplusplus`. Each flag is confirmed against the selected KDK before
adoption; the list is a baseline, not a substitute for verification.

### 6.3 Info.plist

- `OSBundleLibraries` KPI versions are read from a comparable kext in the
  installed KDK. Verified 2026-08-11: `8.0.0` for `com.apple.kpi.iokit` and
  `com.apple.kpi.libkern` matches `IOPCIFamily.kext` in KDK_26.5.2_25F84
  (Section 2.3); `kext/Info.plist` records `HugeGpuKpiVersionStatus =
  VerifiedAgainstKdk26.5.2_25F84`.
- The target configuration keys added in this change are documented in
  `kext/Info.plist` and mirrored in `kext/README.md`.

## 7. Signing Policy (Deferred)

Decision (2026-08-11): Gate A bring-up defaults to the lowest-security mode,
Permissive Security with SIP disabled and an intentionally unsigned
development Kext. See `docs/07` Section 5.1 for the decision, exit condition,
and reversal commands. Reduced Security plus a signed kext remains the final
distribution goal and is deferred.

Source basis:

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
  SIP disabled under Permissive Security. This is the default Gate A path.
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
resolved. The real adapter, service, and platform wrapper sources are compiled
against the mock-only IOKit shim under `kext/shim`
(`hugegpu_kext_shimmed` target) and are host/mock-tested. The separate
`hugegpu_kext_kdk_probe` target compiles the same production sources against
the real SDK Kernel.framework headers with arm64e `-mkernel` flags; this is a
compile-only probe and the shim never enters the target Kext.

## 9. KDK API Verification Checklist

The following results were obtained from the active macOS SDK public
`System/Library/Frameworks/Kernel.framework/Headers` on 2026-08-11. The KDK
provides matching kernel artifacts and private platform headers; it does not
duplicate the public IOKit/libkern header tree.

- **Compile-confirmed:** `IOWorkLoop::workLoop()` and
  `IOCommandGate::commandGate()` return `OSPtr<T>`. The SDK's
  `libkern/c++/OSPtr.h` defines `OSPtr<T>` as `T *` unless
  `IOKIT_ENABLE_SHARED_PTR` is explicitly enabled. `addEventSource` and
  `removeEventSource` are available with the expected `IOReturn` result.
- **Compile-confirmed:** `IOPCIDevice::configRead16/32` and
  `configWrite16/32` exist. The vendor, device, command, status, and BAR0
  constants are defined; command/status resolve to offsets `0x04` and `0x06`.
- **Source-confirmed, policy pending:** `setBusMasterEnable(bool)` exists but
  is API-deprecated in favor of `setBusLeadEnable(bool)` since macOS 12.4.
  No production call is enabled in Gate A/B; the future Gate G path must use
  the audited API and read back the command register.
- **Source-confirmed, runtime behavior unverified:** command offset `0x04`
  and status offset `0x06` are confirmed. Status W1C behavior is not encoded
  from headers and remains pending the PCI specification/reference audit in
  `docs/01` Section 26.3.
- **Compile-confirmed, runtime behavior unverified:**
  `getDeviceMemoryWithRegister(UInt8)` and BAR0 are present. BAR mapping and
  cache policy remain fail-closed and are not exercised by the probe.
- **Compile-confirmed:** arm64 exposes `OSReadLittleInt32` and
  `OSSynchronizeIO`; the Gate B read path compiled with these declarations.
  Posted-read visibility and hardware ordering remain unverified.
- **Source-confirmed, not implemented:** `IOUserClient::externalMethod`,
  `IOExternalMethodArguments`, and dispatch structures exist. The production
  UserClient is a later Gate and no client boundary is exposed by this probe.

The SDK marks `IOPCIDevice` `__kpi_deprecated("Use PCIDriverKit")`. The probe
uses the recorded exception `-Wno-deprecated-declarations` because this
project intentionally targets a legacy IOKit Kext PCI path; DriverKit is a
separate architecture outside the current scope. Apple-header
`-Winconsistent-missing-override` warnings are also suppressed as a header
compatibility exception. Both exceptions are limited to the KDK probe target.

## 10. Tests and Diagnostics

- Host and mock Gate A/B tests must remain green after adapter changes. The
  suite is 25 targets, including `NvidiaGpuServiceTests`, `PciDeviceTests`,
  `MmioRegionTests`, and `DiagnosticUserClientTests`, which compile and run
  the real Kext IOKit-coupled sources against the mock-only `kext/shim`.
- The three hardware tools keep a deferred status on the current host but now
  implement a bounded CLI, a stable JSON result schema, and a
  `DiagnosticTransport` abstraction. On macOS a KDK `IokitDiagnosticTransport`
  is the only missing piece.
- A result from `hugegpu_kext_shimmed` is reported only as host/mock-tested.
  A KDK build is reported only as `compiled`; no runtime or hardware claim is
  implied. The active KDK `25F84` now matches the host, but the current
  `Info.plist` has no matching personality and the Kext has not been linked,
  signed, loaded, or hardware-tested.

## 11. Acceptance Criteria

The KDK bring-up passes only when:

- The exact macOS build and matching KDK are recorded and `kmutil` recognizes
  the KDK.
  Status as of 2026-08-11: KDK `25F84` is installed and verified against the
  running macOS 26.5.2 host. Load/run acceptance remains deferred for the
  separate security, personality, provider, and hardware prerequisites.
- `kext/Info.plist` KPI versions match the KDK.
  Status: `8.0.0` verified against `IOPCIFamily.kext` in the installed KDK.
- The Gate A/B Kext compiles for arm64e with warnings as errors except recorded
  KDK exceptions.
  Status: `compiled` achieved 2026-08-11 by the matching-KDK script (15 Gate
  A/B production sources, arm64e, `-mkernel`, warnings-as-errors with the two
  recorded header exceptions) and an arm64e Kext bundle link. This is not a
  signed or loadable Kext.
- `StartupPlatform` KDK adapter passes the KDK API verification checklist.
  Status: compile-time API shape and ABI checks passed in the real SDK probe;
  PCI register semantics, BAR mapping policy, and runtime ownership remain
  pending hardware/reference validation.
- The development `LifecycleOnly` personality starts, and the diagnostic
  protocol (version / snapshot / driver-state / health) returns valid responses.
  Status: matching host/KDK is present; startup remains deferred pending
  signing, personality approval, provider ownership, and hardware acceptance.
- The reported result uses exactly one of `compiled`, `KextLifecycleReady`,
  `PciAccessReady`, `PciIdentityReady`; never a stronger claim.

## 12. Deferred Test Record

```text
Test status: arm64e bundle compile/link passed; load/run acceptance deferred
KDK installed: Kernel Debug Kit 26.5.2 build 25F84
KDK install path: /Library/Developer/KDKs/KDK_26.5.2_25F84.kdk
KDK SHA256: faef4393becf65c88a2791770904909babf1826d23d2ea478bf878a6417851ab
KDK kernel version: Darwin 25.5.0 (xnu-12377.121.10~1)
Current dev host: macOS 26.5.2 build 25F84 (Darwin 25.5.0, xnu-12377.121.10~1)
Host/KDK match: exact kernel build match confirmed
Command (compile-only probe):
  cmake -S . -B build/kdk-probe -DCMAKE_BUILD_TYPE=Debug
    -DHUGEGPU_BUILD_HOST_TESTS=OFF -DHUGEGPU_BUILD_KEXT_SHIM=OFF
    -DHUGEGPU_BUILD_KEXT_KDK_PROBE=ON
  cmake --build build/kdk-probe --target hugegpu_kext_kdk_probe --parallel
Probe target: `hugegpu_kext_kdk_probe`
Probe result: `compiled` with arm64e Kext bundle link; no signing, staging,
  load, or runtime claim
Required host (load/run): current Apple Silicon host, macOS 26.5.2 build 25F84
Required OS/KDK for load: matching macOS 26.5.2 build 25F84 and KDK 25F84
Required enclosure/GPU: Thunderbolt enclosure and RTX 2080 with captured PCI IDs
Kext mode: LifecycleOnly first
Reason load/run deferred: exact host/KDK match and arm64e bundle link are now
  present, but code signing, Reduced Security verification, matching personality
  approval, provider ownership, and hardware Gate A/B acceptance remain
  incomplete. `kmutil print-diagnostics` reports `Bad code signature` while
  dependency resolution succeeds.
Expected success: Gate A acceptance on the current macOS 26.5.2 build 25F84
Unverified risks: KDK ABI, signing/security boot config, provider ownership,
  PCI command/status write behavior, BAR0 mapping policy, kernel-build
  signing/security state, personality approval, provider ownership, and
  hardware behavior
```

## 13. Evidence Gaps

- Exact installed macOS build on the target Mac.
  Closed 2026-08-11: current target host and KDK are both build `25F84`
  (Darwin 25.5.0).
- KPI version strings from the installed KDK.
  Closed 2026-08-11: `8.0.0` verified against `IOPCIFamily.kext` in
  KDK_26.5.2_25F84 (Section 2.3).
- RTX 2080 subsystem ID and BOOT0 values from the actual card.
  Still TBD at Gate B.
- Whether the enclosure exposes the GPU with a usable BAR0 and no competing
  owner. Still TBD.
- Exact signing and entitlement requirements for the selected macOS 26 release.
  Still TBD.
- Behavior of the selected KDK for each item in Section 9.
  Compile-time portions are closed by the arm64e probe; runtime ownership,
  register behavior, BAR mapping, and UserClient behavior remain pending.
- A signed and loadable Kext on the matching host.
  Still TBD; no personality is enabled and no hardware acceptance has run.
