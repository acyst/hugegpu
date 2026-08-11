# Gate A Deployment: Signing, Load, and Diagnostic Transport

## Part 8: macOS 26.5.2 Gate A Deployment Plan

Status: plan written; implementation not started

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
