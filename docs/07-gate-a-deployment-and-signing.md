# Gate A Deployment: Signing, Load, and Diagnostic Transport

## Part 8: macOS 26.5.2 Gate A Deployment Plan

Status: plan written; P2 (UserClient + transport sub-items) implemented and
host/mock-tested; P0/P1/P3 (staging) not started

This plan moves the Gate A Kext from `compiled + linked bundle` to a
`KextLifecycleReady` result on the recorded macOS 26.5.2 build `25F84` host. It
does not enable any personality beyond the minimal approved `LifecycleOnly`
one, and it does not authorize MMIO, DMA, interrupt, firmware, PCI command
mutation, GPU VM, FIFO, or compute access.

## 1. Preconditions (Recorded State as of 2026-08-11)

- Host: macOS 26.5.2 build `25F84`, Darwin 25.5.0, xnu-12377.121.10~1.
- KDK: `Kernel Debug Kit 26.5.2 build 25F84` installed at
  `/Library/Developer/KDKs/KDK_26.5.2_25F84.kdk`; SHA256 verified.
- KDK kernel version string equals the running `uname` kernel version.
- 14 Gate A/B production sources compile for arm64e with `-mkernel` and
  warnings-as-errors; the development bundle links as
  `build/sdk-arm64e/HugeGpuKext.kext` (KEXTBUNDLE, NOUNDEFS).
- Host and mock tests: 23/23 pass in Debug and ASan/UBSan builds.
- `kmutil print-diagnostics` on the unsigned bundle: `Dependencies: OK`,
  `Authenticating extension failed: Bad code signature`.
- `kext/Info.plist` KPI versions `8.0.0` verified against
  `IOPCIFamily.kext` in the matching KDK.

## 2. Scope

Gate A deployment includes:

- Boot-security configuration on the target host.
- A minimal `LifecycleOnly` personality with an approved match dictionary.
- Kext signing for the development path.
- `kmutil` bundle validation and AuxKC staging.
- A KDK `IOUserClient` that marshals `shared/abi/ProtocolAbi.h` into the
  existing `kext/diagnostics/DiagnosticProtocol` dispatch core.
- An `IokitDiagnosticTransport` for the hardware tools.
- The `gpu-lifecycle-test` run path on the target host.
- Recording the Gate A acceptance evidence.

Gate A deployment excludes:

- `PciSnapshot` and `Bar0Identity` personalities (Gate B).
- PCI command mutation, BAR mapping, DMA, interrupt, firmware, GPU VM, FIFO,
  and compute.
- Any MMIO read or write.
- A production UserClient surface beyond the four read-only selectors.

## 3. Fixed Safety Boundary

- `IOKitPersonalities` stays empty until the match dictionary in Section 5 is
  approved.
- The `LifecycleOnly` personality matches only an approved NVIDIA Turing PCI
  function; it never matches by broad wildcard.
- The Kext service does not publish until the controller reaches the planned
  safe state (`Registered`).
- The UserClient exposes exactly: protocol version, snapshot, driver-state,
  and health-check. No selector reads MMIO, PCI config, BAR, DMA, interrupt,
  or firmware state.
- Bus Master remains disabled; no PCI command bit is changed in Gate A.
- No BAR0 mapping is created in Gate A.
- Staging and loading occur only after `kmutil print-diagnostics` passes and
  the boot-security path is recorded.
- Any boot with a partial or failed staging state must be recoverable by the
  documented rollback procedure in Section 8.

## 4. Evidence Classification

- Nouveau source facts remain `source-confirmed` per the rule in
  `PROVENANCE.md` Section 2.1; they are used here only for device/chipset
  identification, never for Apple KDK, signing, or boot-security behavior.
- Signing, AuxKC, and boot-security behavior is Apple-platform evidence only:
  recorded from Apple documentation, the installed KDK tools, or a
  reproducible host observation. No Nouveau or Linux-derived claim substitutes
  for it.
- Results use exactly one of `compiled`, `KextLifecycleReady`,
  `PciAccessReady`, `PciIdentityReady`; never a stronger claim.

## 5. P0: Boot Security and Development Signing

### 5.1 Decision: Default to the Lowest-Security Bring-Up Mode

The project defaults to the lowest-security deployment mode for Gate A
bring-up:

- **Security mode:** Permissive Security with System Integrity Protection
  disabled (reachable only from recoveryOS via `csrutil disable`).
- **Kext signing:** intentionally unsigned for the development bundle. With
  SIP off, the kext signature is not enforced during AuxKC generation (source:
  Apple Platform Security, "Securely extending the kernel in macOS",
  `support.apple.com/guide/security/securely-extending-the-kernel-sec8e454101b/web`,
  recorded in `docs/05` Section 7).
- **Boot security:** the host must be switched to Permissive Security before
  any staging; this is an explicit, recorded system-wide change, not an
  implicit one.

Rationale:

- This is the only bring-up path that can validate `KextLifecycleReady`
  without depending on kext signing certificates and entitlement approval,
  which remain unverified for macOS 26.5.2 (`docs/07` Section 11).
- Reduced Security plus a signed kext remains the final distribution goal and
  is deferred, not abandoned (`docs/05` Section 7).

Consequences and limits:

- A host in Permissive Security is not a general-use machine; the plan
  requires a dedicated test session and documents the security-mode change
  and its reversal (`csrutil enable` from recoveryOS).
- The unsigned path proves lifecycle behavior only. It is never reported as a
  signed-distribution result.
- If the target host cannot or must not leave full Secure Boot, this plan
  stops at the blocker record and the signed Reduced Security path becomes
  the active default for that host.

Exit condition for the lowest-security default:

- Gate A passes in Permissive Security mode. The signed Reduced Security path
  is then planned separately as a distribution hardening item before any
  wider deployment.

Tasks:

1. On the target host, record `csrutil status` and the Secure Boot policy
   (`csrutil secure-boot` / NVRAM boot-args where applicable) before any
   change.
2. Switch the host to Permissive Security from recoveryOS
   (`csrutil disable`), record the command and the post-change
   `csrutil status` output, and reboot.
3. Produce the intentionally unsigned development bundle and record the
   `codesign -dv` output showing no valid signature.
4. Run `kmutil print-diagnostics` on the bundle and require
   `Authenticating extension failed` to disappear while `Dependencies: OK`
   remains.
5. Record the reversal command (`csrutil enable` from recoveryOS) in the test
   record.

Failure behavior:

- If `kmutil` still reports bad code signature after the security-mode
  change, stop; record the exact `kmutil` and `codesign` output. Do not
  attempt `kmutil install` or AuxKC rebuild.
- If the host is in full Secure Boot or cannot be switched to Permissive
  Security, record the blocker and the required security-mode change; do not
  stage under full Secure Boot.

## 6. P1: LifecycleOnly Personality Approval

The current `kext/Info.plist` `IOKitPersonalities` is empty by design. This
plan approves one restricted development personality:

- `IOProviderClass`: `IOPCIDevice`.
- `CFBundleIdentifier`: the project bundle identifier.
- Match dictionary: `IOPCIPrimaryMatch` limited to the source-confirmed
  NVIDIA vendor and the RTX 2080 device IDs already in
  `kext/device/SupportedDevices.cpp` (`0x10de` + `0x1e82`, `0x1e87`, `0x1e90`),
  OR a single recorded subsystem ID captured from the actual board before the
  personality is enabled.

Rules:

- No wildcard PCI match.
- The personality is removed or disabled before any Gate B personality is
  added.
- The personality name and `HugeGpuPersonalityStatus` value in `Info.plist`
  are updated in the same change.
- No second personality may be added in this plan.

Failure behavior:

- If the matched device is not a supported RTX 2080 entry, `start` fails and
  the diagnostic snapshot records `ProviderValidationFailed`; the Kext does
  not publish a service.

## 7. P2: KDK Diagnostic UserClient and Transport

The portable `DiagnosticProtocol` dispatch core (`kext/diagnostics/
DiagnosticProtocol.*`) has no IOKit dependency. This plan adds the KDK
boundary:

1. `kext/diagnostics/DiagnosticUserClient.*`: an `IOUserClient` subclass that
   - uses `IOExternalMethodDispatch2022` (or the audited dispatch form from
     `docs/05` Section 9),
   - validates the input structure with `DiagnosticAbiValidation`,
   - calls the existing `DiagnosticProtocol::dispatch` core,
   - copies the typed response back without kernel pointers, IOVAs, or
     physical addresses,
   - enforces one client, no MMIO selectors, and bounded request sizes.
2. A matching `kext/shim` extension so host/mock tests exercise the real
   marshalling class against the shim.
3. `tools/common/IokitDiagnosticTransport.*`: implements
   `DiagnosticTransport` using `IOServiceGetMatchingService` +
   `IOConnectCallStructMethod` for `queryVersion` and `querySnapshot`.
4. Wire `gpu-lifecycle-test` to prefer `IokitDiagnosticTransport` when
   available and fall back to `UnavailableTransport` (deferred JSON result)
   when not.

### 7.1 P2 Implementation Status (2026-08-11)

Implemented and host/mock-tested:

- `kext/diagnostics/DiagnosticUserClient.h/.cpp`: classic `externalMethod`
  override (Section 13.5), single dispatch entry
  (`HUGEGPU_USERCLIENT_METHOD_DISPATCH`), `initWithTask`, `clientClose`,
  `setStore`/`setService` binding, and a single-client service reference.
- `kext/NvidiaGpuService::newUserClient`: type check, single-client
  enforcement (`kIOReturnExclusiveAccess`), store/bind-ID binding.
- Shim: `kext/shim/IOKit/IOUserClient.h` (IOExternalMethodArguments,
  IOExternalMethodDispatch, IOUserClient with `kShimTagIOUserClient`),
  `IOService::newUserClient`, and IOReturn constants matching
  `IOKit/IOReturn.h`.
- `shared/abi/ProtocolAbi.h`: `HUGEGPU_USERCLIENT_TYPE_DIAGNOSTIC` and
  `HUGEGPU_USERCLIENT_METHOD_DISPATCH`.
- `tests/mock/DiagnosticUserClientTests.cpp`: dispatch of all four selectors,
  published/offline/not-published states, malformed request rejection,
  bad-argument rejection, repeated-query immutability, service-level
  newUserClient lifecycle, and service-bound dispatch.
- CMake: `hugegpu_kext_shimmed`, `hugegpu_kext_kdk_probe`, and
  `scripts/compile-kext-sdk.sh` all include the new source.

Verification:

- Host suite: 24/24 tests pass (Debug).
- ASan/UBSan: 24/24 tests pass.
- KDK probe: compiles against the real Kernel.framework headers.
- arm64e bundle: links with `NOUNDEFS`.

Not implemented (this plan section remains open):

- The KDK `IOExternalMethodDispatch2022` table (deferred by Section 13.5).
- Personality approval (P1) and staging (P0/P3).

### 7.2 P2 Transport Sub-Item Implementation Status (2026-08-11)

Implemented and verified:

- `tools/common/IokitDiagnosticTransport.h/.cpp`: user-space transport that
  finds the published service by IOClass (`NvidiaGpuService`) plus bundle
  identifier (`org.hugegpu.driver.HugeGpuKext`), opens one
  `HUGEGPU_USERCLIENT_TYPE_DIAGNOSTIC` connection, and issues the single
  dispatch method (`HUGEGPU_USERCLIENT_METHOD_DISPATCH`) via
  `IOConnectCallStructMethod` with the protocol selector in the request body.
  `available()` is false when the Kext is not loaded.
- `tools/common/ToolRun.*`: the bounded version+snapshot query loop shared by
  all three tools, with an injected `DiagnosticTransport` so the loop is
  host-testable. `tests/host/ToolRunTests.cpp` covers success, zero
  iterations, version-query failure, protocol-version mismatch,
  snapshot-query failure, snapshot-mode mismatch, per-tool expected modes,
  and timeout-budget triggering.
- All three tools (`gpu-lifecycle-test`, `gpu-pci-snapshot`,
  `gpu-bar0-identity`) prefer `IokitDiagnosticTransport` on macOS and fall
  back to `UnavailableTransport` (deferred JSON, exit 2) otherwise. Each
  tool checks its own expected snapshot mode (`LifecycleOnly`,
  `PciSnapshot`, `Bar0Identity`).
- CMake: on `APPLE`, `hugegpu_tools_common` compiles the transport and links
  `-framework IOKit -framework CoreFoundation`; other platforms are
  unaffected (docs/07 Section 13.7).
- CI (`compile-kext-sdk.yml`): builds the three tools on the macOS runner and
  asserts the deferred JSON result (status `deferred`, `hardware_access`
  false, exit 2) because no Kext is loaded there.

Verification on the current host (no Kext loaded):

- All three tools report `deferred` with `hardware_access: false` and exit 2,
  as designed.
- Host suite: 25/25 (Debug) and 25/25 (ASan/UBSan), including
  `ToolRunTests`.
- arm64e bundle still links with `NOUNDEFS`.

Not implemented:

- Service-side reachability on a loaded Kext (requires P0/P1 staging).
- Live tool runs against a loaded Kext (requires P0/P1 staging).

The ABI stays `shared/abi/ProtocolAbi.h` version 1. No new selector is added
in this plan.

Failure behavior:

- Malformed input returns a deterministic `HugeGpuProtocolStatus`; the
  client connection is not terminated for a bounded number of malformed
  requests.
- Client exit or connection close releases the client reference; the
  snapshot store remains immutable.
- No selector may cause a hardware read.

## 8. P3: Staging, Load, and Rollback

Tasks:

1. After P0-P2 pass and the personality is approved, stage the bundle:
   `kmutil install` (or the equivalent AuxKC rebuild) with the recorded
   command.
2. Reboot and verify the Kext appears in `kmutil showloaded` with the
   expected version.
3. Run `gpu-lifecycle-test` with bounded iterations and record JSON output.
4. Execute the Gate A acceptance procedure in Section 10.
5. Record the recovery path: remove the bundle from AuxKC
   (`kmutil uninstall` or equivalent), rebuild, reboot, and verify the device
   back to baseline with no Kext loaded.

Failure behavior:

- A failed staging must not leave a partially booted AuxKC; follow the
  recorded rollback before retrying.
- A kernel panic during Gate A testing is treated as a blocker: capture the
  panic report, revert to baseline, and update the plan before retrying.
- The development Kext must never be present during unrelated system use;
  the plan records a dedicated test session for every load.

## 9. Required Tests and Diagnostics

Host and mock (must be added in this plan before hardware execution):

- `DiagnosticUserClientTests` (mock): selector validation, size/version
  rejection, reserved-field rejection, offline/not-published status, client
  close, and repeated immutable queries.
- `IokitDiagnosticTransportTests` (host): URL/transport-level negative cases
  remain host-side where the shim allows.

Hardware tools (must exist and be runnable in deferred mode before execution):

- `gpu-lifecycle-test` with `--iterations`, `--timeout-ms`, `--json`,
  `--seed`.
- The tool reports `deferred` with `hardware_access: false` when no
  `IokitDiagnosticTransport` is available.

Deferred test record (format per `docs/01` Section 23):

```text
Test status: deferred until signing and personality approval complete
Command: bash scripts/compile-kext-sdk.sh; kmutil print-diagnostics
Required host: Apple Silicon Mac, macOS 26.5.2 build 25F84
Required OS/KDK: macOS 26.5.2 build 25F84; KDK_26.5.2_25F84.kdk
Required enclosure/GPU: Thunderbolt enclosure + RTX 2080 with recorded IDs
Kext mode: LifecycleOnly
Reason deferred: security-mode verification, signing, and personality
  approval not yet complete on the target host
Expected success: Gate A acceptance criteria in Section 10
Unverified risks: KDK signing/entitlement behavior, AuxKC rebuild,
  provider ownership, boot-security mode, competing service claims
```

## 10. Gate A Acceptance Criteria

Gate A deployment passes only when, on the recorded host:

1. The exact macOS build, KDK, security mode, and signing path are recorded.
2. `kmutil print-diagnostics` passes authentication and dependency
   resolution for the staged bundle.
3. The Kext loads and matches exactly the approved `LifecycleOnly`
   personality; `kmutil showloaded` lists it.
4. `gpu-lifecycle-test` completes its bounded iterations with:
   - service discovery of exactly one expected service,
   - protocol version, snapshot, driver-state, and health queries returning
     valid typed responses,
   - lifecycle-only mode reporting no MMIO identity,
   - clean client connect/disconnect,
   - clean exit on signal.
5. Normal stop, provider termination, repeated shutdown, and client exit
   leave no open connection, retained snapshot, or residual service.
6. The kernel log contains no unknown fault or interrupt storm and no MMIO,
   DMA, interrupt-configuration, or PCI-command-mutation event.
7. After unload, the device returns to the recorded baseline; the rollback
   path was executed at least once.
8. The result is reported as `KextLifecycleReady` or lower, never stronger.

## 11. Evidence Still Missing

- The exact signing and entitlement requirements for macOS 26.5.2
  development kexts (recorded certificate and `codesign` invocation).
- The target host's actual boot-security mode and whether it can be changed
  for the test session.
- The RTX 2080 board's subsystem vendor/device ID and the enclosure's
  provider tree.
- Whether another Apple service claims the matched PCI function.
- The behavior of `IOUserClient::externalMethod` marshalling on the exact
  KDK (runtime verification of Section 9 compile-time findings).

## 12. Entry Conditions for the Next Plan

- Gate B (PCI snapshot and BAR0 identity) implementation may be planned after
  this plan's mock tests exist, but must not run on hardware until Gate A is
  `KextLifecycleReady`.
- Gate C/D interrupt and IOMMU work remains gated on Gate B
  hardware verification per `docs/01` Section 25.
- No GSP, GPU VM, FIFO, or compute work may begin from this plan.

## 13. Implementation Analysis (2026-08-11)

This section records the concrete implementation analysis for P2/P3/P1, with
SDK header evidence. It is part of the plan; implementation follows it.

### 13.1 Reusable Existing Interfaces

- `DiagnosticProtocol::dispatch(const void *request, size_t requestSize,
  void *response, size_t responseCapacity)` (`kext/diagnostics/
  DiagnosticProtocol.cpp:133`) is IOKit-free and matches the
  `IOExternalMethodArguments` structure-in/structure-out shape directly.
- `DiagnosticSnapshotStore` lives in `KextStartupPlatform` and is exposed via
  `snapshotStore()` (`kext/platform/KextStartupPlatform.h:78`).
- `NvidiaGpuService::diagnosticSnapshotStore()` exposes the store to a
  UserClient (`kext/NvidiaGpuService.h:37`).
- `registerService()` (`kext/platform/KextStartupPlatform.cpp:119`) publishes
  the service before any client can connect.

### 13.2 New Components

1. `kext/diagnostics/DiagnosticUserClient.*`: an `IOUserClient` subclass that
   overrides `initWithTask`, `externalMethod`, and `clientClose`.
2. `NvidiaGpuService::newUserClient` override.
3. Shim extensions: `kext/shim/IOKit/IOUserClient.h`, `IOService::newUserClient`,
   `task_t`/`OSDictionary` declarations, and a `kShimTagIOUserClient` tag.
4. `tools/common/IokitDiagnosticTransport.*`: user-space transport.
5. `kext/Info.plist` `IOKitPersonalities` entry for the approved personality.

### 13.3 SDK Evidence (macOS 26.5 SDK Kernel.framework/Headers)

- `IOUserClient` is abstract: `OSDeclareAbstractStructorsWithDispatch`
  (`IOKit/IOUserClient.h:190`). The shim must therefore provide an
  `IOUserClient` shape that is concrete enough for `DiagnosticUserClient` to
  subclass while keeping the same override signatures.
- `initWithTask(task_t owningTask, void *securityID, UInt32 type,
  OSDictionary *properties)` (`IOUserClient.h:313`).
- `clientClose(void)` (`IOUserClient.h:322`).
- `externalMethod(uint32_t selector, IOExternalMethodArguments *arguments,
  IOExternalMethodDispatch *dispatch = NULL, OSObject *target = NULL,
  void *reference = NULL)` (`IOUserClient.h:222`).
- `IOExternalMethodArguments` exposes `structureInput`/`structureInputSize`
  and `structureOutput`/`structureOutputSize` (`IOUserClient.h:134-143`).
- `IOExternalMethodDispatch2022` adds `allowAsync` and `checkEntitlement`
  (`IOUserClient.h:168`).
- `IOService::newUserClient(task_t, void *, UInt32 type, OSDictionary *,
  IOUserClient **handler)` with `LIBKERN_RETURNS_RETAINED`
  (`IOKit/IOService.h:1454`). The base implementation returns
  `kIOReturnUnsupported`.
- User-space: `IOServiceGetMatchingService` (`IOKitLib.h:430`),
  `IOServiceOpen` (`IOKitLib.h:591`), `IOConnectCallStructMethod`
  (`IOKitLib.h:856`).

### 13.4 Decision: Single Dispatch Entry with In-Body Selector

`IOConnectCallStructMethod` carries a selector argument, and the protocol
request structure also carries a selector (`kHugeGpuProtocolSelector*`).
This plan fixes the outer method selector to one value
(`kHugeGpuUserClientMethodDispatch`) and keeps selector validation inside
`DiagnosticProtocol::dispatch`. Rationale:

- The dispatch core already validates the selector and rejects unknown values.
- A single external method avoids a second selector namespace that must be
  kept in sync with `ProtocolAbi.h`.
- Structure sizes are enforced by `IOExternalMethodDispatch`
  (`checkStructureInputSize` / `checkStructureOutputSize`) and re-checked by
  `dispatch`.

### 13.5 Decision: Classic `externalMethod` Override for Bring-Up

The plan uses the classic `externalMethod` override for bring-up rather than
the `IOExternalMethodDispatch2022` table. Rationale:

- The dispatch core is IOKit-free and already validates input, so the
  kernel-side dispatch table adds no enforcement for the four read-only
  selectors.
- The classic override compiles against the shim with the same signature,
  avoiding a second macro-family divergence (Section 13.3).
- `IOExternalMethodDispatch2022.allowAsync` stays `0`; `checkEntitlement`
  stays `nullptr` under the lowest-security default and is revisited in the
  signed Reduced Security path.

### 13.6 Lifecycle and Ownership

- `newUserClient` returns the new client via `*handler` with the +1 retain
  from `new`. The service stores the client pointer for the single-client
  check without an additional retain; `clientClose` clears it before IOKit
  releases the client.
- `DiagnosticUserClient` holds a `const DiagnosticSnapshotStore *` and the
  driver build ID, constructing a `DiagnosticProtocol` per `externalMethod`
  call; the store outlives the client because the service owns
  `KextStartupPlatform` and IOKit closes clients before `IOService::free`.
- The service rejects a second open with `kIOReturnExclusiveAccess` and an
  unknown `type` with `kIOReturnBadArgument`.

### 13.7 Tooling and Build Impact

- `IokitDiagnosticTransport` requires `-framework IOKit` and is macOS-only;
  it must be conditionally compiled so the host library and sanitizer builds
  stay portable. `gpu-lifecycle-test` prefers it and falls back to
  `UnavailableTransport`.
- The KDK probe (`hugegpu_kext_kdk_probe`) and the shimmed library both gain
  `DiagnosticUserClient.cpp`.
