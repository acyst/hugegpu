# Gate A/B Deferred Test Record

Status: host/mock-tested; matching-KDK arm64e bundle compiled and linked;
Kext loading and hardware execution deferred

## Host Test Result

Command:

```text
cmake -S . -B build/host -DCMAKE_BUILD_TYPE=Debug
cmake --build build/host --parallel
ctest --test-dir build/host --output-on-failure
```

Result:

- `DeviceStateTests`: passed.
- `DeviceIdentityTests`: passed.
- `DiagnosticAbiTests`: passed.
- `DiagnosticAbiCTests`: passed.
- `DiagnosticAbiFuzzTests`: passed with 10,000 deterministic iterations using
  seed `0xa61b1f02`.
- `DiagnosticSnapshotTests`: passed for event classification, first-error
  preservation, saturating suppression, three-mode snapshot construction, and
  publish/query/replace/withdraw lifecycle.
- `DiagnosticProtocolTests`: passed for version/snapshot/driver-state/health
  selectors, malformed request rejection, offline and not-published behavior,
  and immutable repeated queries.
- `DiagnosticProtocolFuzzTests`: passed with 20,000 deterministic iterations
  using seed `0x5eedcafe`.
- `IdentityRegisterTests`: passed.
- `PciSnapshotFuzzTests`: passed with 10,000 deterministic iterations using
  seed `0x4b1d5eed`.
- `PciSnapshotValidationTests`: passed.
- `ProtocolAbiCTests`: passed.
- `StartupCleanupTests`: passed.
- `StartupControllerTests`: passed for all three modes, every acquisition
  failure, every cleanup-action failure, and cleanup retry.
- `SupportedDeviceTests`: passed for the RTX 2080 device table entries, lookup,
  and every mismatch classification.
- `ToolJsonTests`: passed for the stable JSON result schema.
- `ToolOptionsTests`: passed for bounded option parsing, duplicate and unknown
  rejection, and value bounds.
- `NvidiaGpuServiceTests`, `PciDeviceTests`, and `MmioRegionTests`: passed.
  These compile and run the real IOKit-coupled Kext sources
  (`NvidiaGpuService`, `KextStartupPlatform`, `PciDevice`, `MmioRegion`)
  against the mock-only IOKit shim under `kext/shim`. They cover the
  `LifecycleOnly` startup to `Registered`, failure injection at every
  acquisition point, unified idempotent shutdown, snapshot publication, and
  `MmioRegion` read guards. This is host/mock testing only; it is not a KDK
  build, and the shim never enters the target Kext.
- `DiagnosticUserClientTests`: passed. The real `DiagnosticUserClient` and
  `NvidiaGpuService::newUserClient` are exercised against the shim
  `IOUserClient`: all four protocol selectors, published/offline/not-published
  states, malformed and bad-argument rejection, repeated-query immutability,
  single-client enforcement, and clientClose re-entry.
- Compiler warnings are errors for the host library and tests.
- A separate ASan and UBSan build passed the same twenty-four CTest targets.
- A separate Release build passed the same twenty-four CTest targets with
  warnings treated as errors.

Sanitizer command:

```text
cmake -S . -B build/sanitizers -DCMAKE_BUILD_TYPE=Debug \
  -DHUGEGPU_ENABLE_SANITIZERS=ON
cmake --build build/sanitizers --parallel
ctest --test-dir build/sanitizers --output-on-failure
```

Release command:

```text
cmake -S . -B build/release -DCMAKE_BUILD_TYPE=Release
cmake --build build/release --parallel
ctest --test-dir build/release --output-on-failure
```

This result is `host-tested`. It is not Kext compilation or hardware
verification.

Covered host invariants include:

- Every startup state can enter the idempotent shutdown progression.
- `LifecycleOnly` uses its single explicit transition to diagnostic readiness.
- Turing `BOOT0` decoding and raw/decoded identity agreement.
- PCI command mutation ordering and unrelated-bit preservation.
- Standard and extended capability bounds, alignment, cycles, unknown IDs, and
  iteration limits.
- Overflow-safe BAR range containment.
- Every acquisition prefix produces exact reverse cleanup with no repeated
  close or unmap.
- The portable startup controller owns mode-specific acquisition order, state
  transitions, first-error preservation, and the cleanup-obligation ledger.
- Cleanup continuation follows resource dependencies. BAR0 unmap, Memory Space
  policy, event-source, work-loop, provider-close, and service-withdraw failures
  retain dependent obligations for a later retry.
- Immutable snapshot release failure does not block hardware cleanup after the
  service has been withdrawn.
- Bus Master verification failure permits CPU-side release but leaves state at
  `ResourcesReleased` and can never report the device as safely `Stopped`.
- A Bus Master disable attempt always creates a shutdown verification
  obligation, including when disable read-back fails.
- A failed Memory Space operation still records whether this driver changed the
  bit, so shutdown cannot omit the required policy restoration.
- C11 and C++17 diagnostic ABI sizes and offsets agree in this native build.
- ABI validation rejects malformed size, version, reserved fields, mode, null,
  truncated, oversized, and unaligned inputs.
- Snapshot validation rejects unknown lifecycle states, unknown or
  misclassified event IDs, and mode-inconsistent hardware data.
- The immutable snapshot store keeps one published copy; a rejected replacement
  leaves the prior data intact and a later controller event cannot mutate it.
- Event state preserves the first error, tracks the last event, and saturates
  the suppressed-error count for consecutive identical errors.
- The read-only protocol dispatch exposes exactly version, snapshot,
  driver-state, and health selectors, rejects every malformed request, and never
  performs platform or hardware access.
- A health-check succeeds even before a snapshot is published, and the version
  query remains available after the store is withdrawn.
- The project-owned supported-device table contains only reviewed entries with
  exact source references. The RTX 2080 entries (device IDs `0x1e82`, `0x1e87`,
  `0x1e90`, TU104) are source-confirmed but not yet hardware-verified; unknown
  device IDs fail closed.
- The three hardware tools now parse a bounded CLI, write a stable JSON schema,
  and report a deferred status with `hardware_access: false` when no IOKit
  transport is available. On macOS the tools use `IokitDiagnosticTransport`
  and the shared host-tested `ToolRun` query loop; each tool falls back to
  the deferred JSON result when the Kext is not loaded (docs/07 Section 7.2).
- `ToolRunTests`: passed for the shared bounded query loop (success, failure
  injection, protocol-version and snapshot-mode mismatch, and timeout
  budget).
- The Gate B MMIO allowlist contains exactly typed `BOOT0` and `BOOT1` 32-bit
  reads, both gated to exactly the `Bar0Mapped` acquisition state.
- Identity stability validation uses three bounded sample pairs and rejects
  all-ones, mismatched, and unsupported-chipset observations.
- The real `NvidiaGpuService` reaches `Registered` through the controller and
  adapter, publishes a valid immutable snapshot, and releases every resource
  exactly once on unified shutdown. Open, work-loop, command-gate, and
  `addEventSource` failures each fail startup with exact reverse cleanup.
- `PciDevice` rejects reads before open, double-open, and close without open.
- `MmioRegion` rejects misaligned, out-of-bounds, and not-allowlisted offsets
  before any access and releases its map exactly once.
- The mock-only IOKit shim compiles the real Kext IOKit-coupled sources with
  warnings as errors; this remains host/mock testing, not KDK compilation.

Still deferred:

- Rosetta x86_64 ABI conformance on macOS.
- Kext signing, staging, loading, and AuxKC validation.
- All Kext, UserClient, and target-hardware negative tests.

## Kext Build Deferral

Test status: matching-KDK bundle compile/link passed; load/staging deferred

Command:

```text
bash scripts/compile-kext-sdk.sh
```

Result: 14 Gate A/B production sources compiled with `-mkernel` and linked as
an arm64e `KEXTBUNDLE` with `NOUNDEFS` against the matching macOS 26.5.2 KDK
(`25F84`).

Required host: Apple Silicon host running macOS 26.5.2 build `25F84`.

Required OS/KDK: macOS 26.5.2 build `25F84` and
`/Library/Developer/KDKs/KDK_26.5.2_25F84.kdk`.

Required enclosure/GPU: exact Thunderbolt enclosure and Turing board with
recorded PCI and subsystem IDs.

Kext mode: `LifecycleOnly` first.

Reason load/staging deferred:

- `kext/Info.plist` intentionally contains no matching personality.
- The host has not yet been switched to the default lowest-security bring-up
  mode (Permissive Security with SIP disabled; see `docs/07` Section 5.1).
- `kmutil print-diagnostics` resolves dependencies but reports `Bad code
  signature` for the intentionally unsigned development bundle, which is the
  expected result until the security-mode change is applied.
- Provider matching and target hardware acceptance remain unverified.

Expected success:

- Kext compiles for arm64e with warnings as errors except documented KDK
  exceptions and links without unresolved symbols.
- The resulting bundle contains only the approved Gate A/B source.
- No unresolved KPI outside the selected public KDK interface is used.

Unverified risks:

- KDK API and ABI compatibility beyond the compile/link result.
- Kext signing, approval, AuxKC, and recovery workflow.
- Provider matching and ownership.
- PCI command/status write behavior.
- BAR0 mapping policy and ordering.

## Hardware Deferral

Test status: deferred

Command: to be provided with the macOS lifecycle harness.

Required host: the selected Apple Silicon Mac with a tested recoveryOS path.

Required OS/KDK: the same versions used for the Kext build.

Required enclosure/GPU: dedicated test enclosure and approved Turing board.

Kext mode order:

1. `LifecycleOnly`
2. `PciSnapshot`
3. `Bar0Identity`

Reason deferred: no target hardware configuration or signed Kext exists.

Expected success: the acceptance criteria in Section 22 of
`docs/01-kext-skeleton-and-startup.md` pass in order.

Unverified risks:

- IORegistry visibility and competing driver ownership.
- Bus Master and Memory Space behavior.
- Assigned BAR inventory and stable `BOOT0`/`BOOT1` reads.
- Stop, provider termination, and cold-power-cycle recovery.
