# Kext Skeleton and Safe Startup

## Part 2: Gates A and B

Status: implementation plan complete for Gates A/B design scope; feasibility recorded

This document defines the first Kext implementation milestone. It covers only
driver lifecycle, PCI ownership, PCI configuration inspection, BAR0 mapping,
and bounded read-only device identification.

It implements architecture Gates A and B from
`docs/00-scope-and-architecture.md`:

- Gate A: the Kext loads, matches, starts, stops, and unloads without enabling
  DMA.
- Gate B: BAR0 identity reads are stable, bounded, and reproducible.

Interrupt handling, DMA, firmware, GPU memory management, FIFO, compute, and a
production UserClient are later phases. This document may define their entry
conditions, but must not implement their hardware behavior.

## 1. Preconditions

Implementation may begin only when the following are available:

- A target macOS version and matching KDK have been selected. The current
  selection is macOS 26.5.2 (build `25F84`) with `Kernel Debug Kit 26.5.2
  build 25F84`; see `docs/05-kdk-configuration-and-platform-bringup.md`.
- The Kext can be loaded for development. Signing is deferred for bring-up:
  with SIP disabled under Permissive Security, kext signatures are not enforced
  during AuxKC generation (Apple Platform Security, "Securely extending the
  kernel in macOS"). A signed build remains the final distribution goal.
- The machine is configured to allow the development Kext to load, which on
  Apple silicon requires Reduced Security and kernel extensions enabled.
- The target NVIDIA PCI function is visible in the IORegistry.
- The target GPU PCI vendor and device IDs have been captured.
- The enclosure and GPU are treated as dedicated test hardware.
- A recovery path exists for a failed boot, including disabling or removing the
  Kext from recoveryOS.

The first hardware test must not use a machine containing unsaved data or a GPU
required for the active macOS desktop.

## 2. Fixed Safety Boundary

The first milestone obeys these non-negotiable rules:

- Bus Master is disabled before any project MMIO access.
- Bus Master remains disabled for the entire milestone.
- No `IODMACommand` is prepared.
- No GPU, PCI function, bridge, or Thunderbolt reset is requested.
- Only BAR0 is mapped.
- BAR1 and BAR2 are not mapped or accessed.
- BAR0 remains kernel-only.
- BAR0 writes are prohibited.
- Interrupt sources are not configured or enabled.
- No firmware is loaded.
- No display, audio, USB-C, or other companion PCI function is claimed.
- No public service is registered until startup reaches a defined safe state.

If the device is already bus-mastering when the driver acquires it, the driver
must disable Bus Master and record that fact. It must not restore Bus Master on
stop in this milestone, because there is no evidence that the pre-existing DMA
owner or GPU execution state is safe to resume.

## 3. Evidence Baseline

The design is based on the following source-confirmed facts.

### 3.1 IOKit lifecycle

`IOService::start()` must balance a successful `super::start()` with
`super::stop()` if later startup fails. A service must be fully ready before
calling `registerService()`.

References:

- `xnu/iokit/IOKit/IOService.h`, `IOService::start`
- `xnu/iokit/IOKit/IOService.h`, `IOService::registerService`
- `xnu/iokit/IOKit/IOService.h`, `IOService::stop`
- `xnu/iokit/IOKit/IOService.h`, `IOService::willTerminate`
- `xnu/iokit/IOKit/IOService.h`, `IOService::didTerminate`

### 3.2 PCI access

`IOPCIDevice` provides configuration-space access, Memory Space control, Bus
Master control, BAR lookup, BAR mapping, interrupt configuration, and reset.
Only the first four categories are used in this milestone.

References:

- `iopcifamily/IOKit/pci/IOPCIDevice.h`, `configRead32`
- `iopcifamily/IOKit/pci/IOPCIDevice.h`, `setMemoryEnable`
- `iopcifamily/IOKit/pci/IOPCIDevice.h`, `setBusLeadEnable`
- `iopcifamily/IOKit/pci/IOPCIDevice.h`,
  `getDeviceMemoryWithRegister`
- `iopcifamily/IOKit/pci/IOPCIDevice.h`,
  `mapDeviceMemoryWithRegister`

The selected KDK may expose `setBusMasterEnable()` instead of, or in addition
to, `setBusLeadEnable()`. The implementation must use the API declared by the
target KDK and keep the compatibility choice in one platform wrapper.

### 3.3 NVIDIA BAR0 identity

Nouveau maps the PRI/BAR0 aperture before reading `NV_PMC_BOOT_0` at BAR0
offset `0x000000`. It derives the chipset from bits in that value and recognizes
Turing chipsets `0x162`, `0x164`, `0x166`, `0x167`, and `0x168` as TU102,
TU104, TU106, TU117, and TU116.

References:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/engine/device/base.c`,
  `nvkm_device_ctor`
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/engine/device/base.c`,
  `nv162_chipset` through `nv168_chipset`
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/engine/device/pci.c`,
  `nvkm_device_pci_resource_idx`

Nouveau also reads `NV_PMC_BOOT_1` at offset `0x000004`. In this milestone it
is diagnostic data only. The driver must not perform Nouveau's historical
endianness-switch write on Apple Silicon. Little-endian operation must first be
confirmed by read-only observations.

## 4. Proposed Repository Skeleton

The first code change should create only the directories needed for Gates A and
B:

```text
kext/
  Info.plist
  NvidiaGpuService.h
  NvidiaGpuService.cpp
  platform/
    PciDevice.h
    PciDevice.cpp
    MmioRegion.h
    MmioRegion.cpp
  device/
    DeviceState.h
    DeviceIdentity.h
    DeviceIdentity.cpp
  diagnostics/
    DiagnosticSnapshot.h

shared/
  abi/
    DiagnosticAbi.h

tools/
  gpu-lifecycle-test/
  gpu-pci-snapshot/
  gpu-bar0-identity/

tests/
  host/
    DeviceStateTests.cpp
    DeviceIdentityTests.cpp
    PciSnapshotValidationTests.cpp
  mock/
    MockPciDevice.h
    StartupCleanupTests.cpp
```

This skeleton is intentionally small. Do not add memory managers, GPU virtual
memory, channels, schedulers, firmware managers, ZLUDA integration, or display
classes in this phase.

## 5. Core Class Responsibilities

### 5.1 `NvidiaGpuService`

`NvidiaGpuService` is the only `IOService` subclass in the first milestone. It
owns the top-level lifecycle and contains no chipset-specific register logic.

Responsibilities:

- Validate and retain the `IOPCIDevice` provider.
- Acquire exclusive provider ownership.
- Create the command-serialization mechanism used by lifecycle transitions.
- Move the device through the startup state machine.
- Invoke cleanup in reverse acquisition order on every failure path.
- Publish a sanitized diagnostic snapshot only after Gate A or Gate B is ready.
- Stop accepting diagnostic clients before teardown begins.
- Handle provider termination and system shutdown notifications.

It must not:

- Calculate BAR indices.
- Perform unchecked MMIO.
- Decode Turing-specific bitfields directly.
- Expose provider or mapping objects to user space.
- Contain interrupt, DMA, firmware, or command-submission code.

### 5.2 `PciDevice`

`PciDevice` is the sole wrapper around `IOPCIDevice` for this milestone.

Responsibilities:

- Open and close the provider.
- Read the PCI identity and command register.
- Enable or disable Memory Space response.
- Disable Bus Master and verify the command bit is clear.
- Inspect assigned BAR descriptors without exposing physical addresses.
- Map and unmap BAR0.
- Return typed errors without logging privileged addresses.

The wrapper records which operations it successfully completed. Cleanup must
use those records rather than inferring ownership from pointer values alone.

The wrapper must not save and restore the full PCI configuration state in this
phase. Restoring an old command register could re-enable DMA. Individual bits
may only be changed according to the explicit shutdown policy in this plan.

### 5.3 `MmioRegion`

`MmioRegion` owns one `IOMemoryMap` and presents checked little-endian reads.

Responsibilities:

- Record the mapped aperture length.
- Reject overflow in `offset + width` calculations.
- Require natural alignment for 16-, 32-, and 64-bit reads.
- Permit reads only from a compile-time allowlist.
- Use the target KDK's supported MMIO access and ordering primitives.
- Release the map exactly once.

The first implementation exposes only `read32()`. Wider or write access must
not be added until a later plan supplies a proven use case and ordering rule.

### 5.4 `DeviceIdentity`

`DeviceIdentity` is a plain fixed-width data structure and decoder. It has no
IOKit dependencies and must be host-testable.

It stores:

- PCI vendor, device, subsystem vendor, and subsystem device IDs.
- PCI revision and class code.
- Bus, device, and function numbers.
- BAR presence and sanitized size information.
- Original and effective PCI command bits relevant to this phase.
- Raw `BOOT0` and `BOOT1` values.
- Decoded chipset, chip revision, card family, and known chip name.
- A set of evidence and warning flags.

Raw values are retained for diagnostics, but no physical BAR address is stored
in the client-visible form.

### 5.5 `DiagnosticSnapshot`

`DiagnosticSnapshot` is immutable once published. It is replaced as one unit
when the device reaches a new safe diagnostic state.

It contains only:

- ABI version and structure size.
- Driver build identifier.
- Current device state.
- Sanitized `DeviceIdentity`.
- Stable event IDs for the first startup error and last transition.
- Counts of suppressed repeated errors.

It must not contain kernel pointers, physical addresses, IOVA values, mapping
tokens, firmware data, or raw registry objects.

## 6. Startup State Machine

Lifecycle is represented by one typed state, not a collection of readiness
booleans.

```text
Constructed
  -> SuperStarted
  -> ProviderValidated
  -> ProviderOpened
  -> WorkLoopReady
  -> BusMasterDisabled
  -> PciSnapshotReady
  -> MemorySpaceEnabled
  -> Bar0Mapped
  -> IdentityKnown
  -> DiagnosticReady
  -> Registered
```

Teardown uses a separate terminal progression:

```text
Any active state
  -> Stopping
  -> Quiesced
  -> ResourcesReleased
  -> Stopped
```

`Failed` is diagnostic information, not an ownership state. The implementation
must retain the precise acquisition state while unwinding so that cleanup knows
which resources exist.

### 6.1 State Transition Rules

- A transition occurs only while lifecycle serialization is held.
- State values only move forward during startup.
- Startup failure immediately begins reverse-order cleanup.
- No cleanup function depends on a later cleanup function having succeeded.
- Cleanup is idempotent and safe after partial initialization.
- `Registered` is reached only after the diagnostic interface can reject all
  unsupported operations safely.
- Once `Stopping` is entered, no new client connection or diagnostic request is
  accepted.
- Provider termination may begin from any active state.
- A second stop or termination notification must not repeat destructive work.

## 7. `start()` Acquisition Sequence

The implementation should keep `start()` readable by expressing each lifecycle
step as one operation with one documented postcondition. The function remains
the visible owner of acquisition order and failure cleanup.

The portable implementation expresses this sequence in
`kext/device/StartupController.*`. `StartupPlatform` supplies one operation per
acquisition and cleanup step; it contains no IOKit types. The controller owns:

- Mode normalization, with unknown values failing closed to `LifecycleOnly`.
- State transitions and first-error preservation.
- The ownership ledger, updated only after an acquisition succeeds.
- Immediate reverse cleanup after startup failure.
- Retention and retry of only those cleanup obligations that failed.

The target Kext platform adapter must preserve each interface postcondition. In
particular, command-gate attachment is transactional, Bus Master disable reports
success only after read-back verification, and Memory Space enable reports
whether this driver changed the bit even when the operation itself fails.

The target KDK adapter is implemented in `kext/platform/KextStartupPlatform.*`.
It is the only IOKit-touching `StartupPlatform` implementation: it validates
and wraps the `IOPCIDevice` provider through `kext/platform/PciDevice`, owns the
work loop, command gate, and diagnostic snapshot store, and calls back into the
service for superclass balancing and registration. The service (`NvidiaGpuService`)
constructs the adapter and the portable controller and delegates every lifecycle
method to the controller.

The real service, adapter, and platform wrapper sources are compiled and
mock-tested against the mock-only IOKit shim under `kext/shim` (Section 20.8).
That result is host/mock-tested only. The separate
`hugegpu_kext_kdk_probe` target now also compiles all Gate A/B production
sources against the real SDK Kernel.framework headers for arm64 with
`-mkernel`; that result is `compiled` only, not linked or loadable. The shim
never enters the target Kext, and every shim declaration remains tied to a
pinned source reference recorded in `docs/05` Section 9.

Cleanup continuation is dependency-aware:

- Failure to withdraw the service blocks all later release because clients may
  still reach the snapshot.
- Failure to unmap BAR0 blocks Memory Space changes and provider release.
- Failure to apply Memory Space policy blocks provider release.
- Failure to remove an event source or release its work loop blocks release of
  the containing lifecycle objects.
- Failure to release an already-withdrawn immutable snapshot does not block
  hardware cleanup; only that snapshot obligation remains for retry.
- Failure to verify Bus Master disabled does not retain CPU-side objects that
  can no longer make the device safer. Cleanup continues, state stops at
  `ResourcesReleased`, and the controller never reports `Stopped`.

### Step 1: Start the superclass

Call `super::start(provider)`.

Postcondition:

- `DeviceState` becomes `SuperStarted`.

Failure behavior:

- Return `false` without touching the provider.

### Step 2: Validate the provider

Require `OSDynamicCast(IOPCIDevice, provider)` to succeed. Confirm vendor ID
`0x10de` through configuration space before performing any write.

Postcondition:

- The provider is retained by normal IOKit attachment semantics.
- `DeviceState` becomes `ProviderValidated`.

Failure behavior:

- Call `super::stop(provider)` and return `false`.

### Step 3: Open the provider exclusively

Call `provider->open(this)` without seizing another active owner in the first
implementation. If another driver owns the function, fail safely rather than
forcing detachment.

Postcondition:

- The Kext has provider ownership.
- `DeviceState` becomes `ProviderOpened`.

Failure behavior:

- Do not alter PCI command bits.
- Unwind through `super::stop(provider)`.

### Step 4: Create lifecycle serialization

Create the work loop and command gate selected by the target KDK. The command
gate serializes state transitions, diagnostic snapshot replacement, and stop.

Postcondition:

- Mutable lifecycle state has one serialization context.
- `DeviceState` becomes `WorkLoopReady`.

Failure behavior:

- Release any partially created event source or work loop.
- Close the provider.
- Call `super::stop(provider)`.

### Step 5: Disable Bus Master

Read the PCI command register, record whether Bus Master was set, disable it via
the target KDK API, and read back the command register.

Postcondition:

- The Bus Master or Bus Lead bit reads as clear.
- `DeviceState` becomes `BusMasterDisabled`.

Failure behavior:

- Treat inability to verify the cleared bit as a fatal startup error.
- Do not map BAR0.
- Do not restore the old Bus Master state.
- Continue normal reverse-order cleanup.

This step does not prove that a previously active GPU has stopped internally.
It only prevents new PCI memory transactions from being initiated as a bus
master. No memory may be freed based on this step alone in later phases.

### Step 6: Capture the PCI snapshot

Read the bounded configuration fields defined in the next section. Inspect BAR
descriptors supplied by `IOPCIDevice`; do not probe BAR size by writing all ones
to configuration space.

Postcondition:

- The sanitized PCI snapshot is complete.
- BAR0 exists and has a non-zero length sufficient for the identity allowlist.
- `DeviceState` becomes `PciSnapshotReady`.

Failure behavior:

- No MMIO mapping has been created.
- Continue reverse-order cleanup.

### Step 7: Enable Memory Space response

Call `setMemoryEnable(true)` and verify the PCI command Memory Space bit. Record
the previous Memory Space state for diagnostic purposes.

Postcondition:

- The endpoint responds to assigned memory BAR accesses.
- Bus Master remains disabled.
- `DeviceState` becomes `MemorySpaceEnabled`.

Failure behavior:

- Do not map BAR0.
- Continue reverse-order cleanup.

### Step 8: Map BAR0

Map only the range associated with `kIOPCIConfigBaseAddress0`. Use the MMIO cache
policy supported by the target KDK for device registers. Do not assume that the
default mapping policy is correct without checking the resulting descriptor and
KDK behavior.

Postcondition:

- One kernel-only `MmioRegion` owns the BAR0 map.
- The mapping length is recorded and validated.
- `DeviceState` becomes `Bar0Mapped`.

Failure behavior:

- Disable Memory Space if this driver enabled it.
- Continue reverse-order cleanup.

### Step 9: Read and decode identity

Read only the approved identity registers. Reject a disconnected-device value
such as `0xffffffff`. Decode the chipset through host-tested pure functions.

Postcondition:

- The raw values are stable across the required repeated reads.
- The chipset is recognized as an explicitly supported Turing target.
- `DeviceState` becomes `IdentityKnown`.

Failure behavior:

- Do not attempt a reset or chipset override.
- Unmap BAR0 and continue reverse-order cleanup.

### Step 10: Publish diagnostics

Create an immutable snapshot and enable only the diagnostic access path defined
for Gates A and B.

Postcondition:

- The snapshot can be read without direct hardware access from the client path.
- `DeviceState` becomes `DiagnosticReady`.

### Step 11: Register the service

Call `registerService()` only after every prior postcondition holds.

Postcondition:

- Clients may discover the service.
- `DeviceState` becomes `Registered`.

No later startup work may be added after `registerService()` in this phase.

## 8. PCI Configuration Snapshot

The PCI snapshot is collected before enabling Memory Space response. It is a
bounded list of known configuration fields, not a dump of all 4 KiB of PCIe
configuration space.

### 8.1 Required Fields

The implementation reads and stores:

| Field | Width | Purpose |
| --- | --- | --- |
| Vendor ID | 16 bits | Require NVIDIA vendor `0x10de` |
| Device ID | 16 bits | Match the approved hardware list |
| Command | 16 bits | Record Memory Space and Bus Master state |
| Status | 16 bits | Record capability-list and error status |
| Revision ID | 8 bits | Identify board-visible silicon revision |
| Programming interface | 8 bits | Sanity-check display-class function |
| Subclass | 8 bits | Sanity-check display-class function |
| Base class | 8 bits | Require the planned PCI class |
| Header type | 8 bits | Require a normal endpoint header |
| Subsystem vendor ID | 16 bits | Record board identity |
| Subsystem device ID | 16 bits | Record board identity |
| Capability-list pointer | 8 bits | Begin bounded standard-capability walk |
| Interrupt line | 8 bits | Diagnostic only; not used for routing |
| Interrupt pin | 8 bits | Diagnostic only |

The exact offsets must use the constants from the target KDK's PCI headers. Do
not duplicate numeric offsets when a public constant exists.

### 8.2 Bounded Capability Walk

The first milestone records capability presence but does not configure a
capability.

Standard capabilities of interest:

- PCI Power Management.
- MSI.
- MSI-X.
- PCI Express.

Extended capabilities of interest:

- Advanced Error Reporting.
- Resizable BAR.
- Access Control Services.
- Alternative Routing-ID Interpretation, ATS, PRI, and PASID, if present.

ATS, PRI, and PASID presence is diagnostic only. It must not be published as a
supported driver capability.

Capability parsing rules:

- Validate every pointer against the configuration-space limit.
- Require standard capability pointers to be naturally aligned.
- Keep a visited-offset bitmap or a strict iteration bound to reject loops.
- Reject a capability whose fixed header crosses the available config space.
- Do not follow a zero next pointer.
- Do not write status, control, mask, or pending bits.
- Record unknown IDs by numeric ID only; do not copy unknown payloads.

The parser is a host-testable component operating on a byte array. Hardware
access only fills that byte array with the approved fields.

### 8.3 Command Register Policy

The snapshot records three command values:

- `commandAtOpen`: first value read after provider ownership.
- `commandAfterBusMasterDisable`: value read after disabling Bus Master.
- `commandAfterMemoryEnable`: value read after enabling Memory Space.

Required invariants:

- Bus Master is clear in the final two values.
- Memory Space may be either clear or set in `commandAtOpen`.
- Memory Space is set only immediately before BAR0 mapping.
- I/O Space is never enabled by this driver.
- No unrelated command bit is intentionally changed.

The implementation must compare before and after values and flag unexpected
changes outside the intended mask.

## 9. BAR Inventory and BAR0 Validation

BAR inventory comes from `IOPCIDevice` resource descriptors. The driver must
not discover BAR size by writing probe values into the BAR registers.

### 9.1 Inventory Fields

For each provider-supplied device-memory range, record only:

- Resource index.
- Associated BAR configuration register, when known.
- Length in bytes.
- Memory versus I/O resource classification.
- Prefetchable attribute, when exposed by the KDK.
- Whether the BAR consumes a 64-bit BAR pair.
- Whether this phase permits mapping the resource.

Physical base addresses are kernel-private and excluded from snapshots, normal
logs, UserClient results, and machine-readable diagnostic output.

### 9.2 BAR Numbering

Nouveau does not assume that logical NVIDIA BAR1 and BAR2 always correspond to
successive PCI resource-array indices. A 64-bit BAR consumes two PCI BAR
register slots.

Reference:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/engine/device/pci.c`,
  `nvkm_device_pci_resource_idx`

The first milestone avoids this ambiguity by mapping BAR0 through
`kIOPCIConfigBaseAddress0`. It still records the remaining provider resources
for later design work, but does not assign them NVIDIA BAR1/BAR2 meanings.

### 9.3 BAR0 Acceptance Rules

BAR0 is accepted only if:

- `getDeviceMemoryWithRegister(kIOPCIConfigBaseAddress0)` succeeds.
- The resource is memory-mapped, not PCI I/O space.
- Its length is non-zero.
- Its length covers the highest allowed offset plus access width.
- The KDK creates one kernel mapping with the required device-memory policy.
- Bus Master remains disabled after mapping.
- `BOOT0` does not read as `0xffffffff`.

No exact BAR0 size is encoded as a universal requirement in this phase. The
observed size is recorded and later hardware plans may impose a generation-
specific minimum after source and hardware confirmation.

### 9.4 Mapping Policy

MMIO cache and ordering behavior must be verified against the selected KDK.
The implementation should use the public `IOPCIDevice` or `IOMemoryDescriptor`
mapping path rather than constructing a mapping from a physical address.

Requirements:

- Never request copy-back cache for register MMIO.
- Keep the map object alive for every register access.
- Use little-endian 32-bit access suitable for PCIe device registers.
- Use the supported I/O ordering primitive after access when required by the
  KDK API contract.
- Do not use a plain non-volatile pointer dereference.
- Do not log the kernel virtual or physical mapping address.

`IOPCIDeviceMappedIO.cpp` provides a source example using
`OSReadLittleInt32()` followed by `OSSynchronizeIO()`. The target KDK's public
interfaces must be checked before adopting those exact calls.

## 10. BAR0 Read Allowlist

The allowlist is represented as typed metadata in the device-identity module.
It is not supplied by the diagnostic client.

The Gate B allowlist contains exactly:

| Name | BAR0 offset | Width | Access | Purpose |
| --- | ---: | ---: | --- | --- |
| `BOOT0` | `0x000000` | 32 bits | Read-only | Chipset and chip revision |
| `BOOT1` | `0x000004` | 32 bits | Read-only | Endianness/vGPU diagnostic |

The allowlist metadata includes:

- Offset.
- Width.
- Allowed lifecycle states.
- Stable diagnostic name.
- Source reference.
- Whether repeated reads are required.

For Gate B, the allowed lifecycle state is exactly `Bar0Mapped`. Once identity
sampling advances to `IdentityKnown`, no later startup state may issue another
identity MMIO read. Published diagnostic queries copy only the immutable
snapshot.

All writes are rejected at compile-time API level because `MmioRegion` has no
write method in this milestone.

Reading strap register `0x101000`, timer registers, interrupt status, VBIOS
windows, or any engine register is outside Gate B. Each requires a later plan
with its own rationale and failure behavior.

## 11. Identity Read Procedure

Identity reads must distinguish a valid value from a transient or disconnected
device.

### 11.1 Stable Read Sequence

The procedure is:

1. Confirm the service is in `Bar0Mapped` state.
2. Confirm Bus Master is still disabled through PCI configuration space.
3. Read `BOOT0`.
4. Perform the required I/O ordering operation.
5. Read `BOOT1`.
6. Repeat the pair a bounded number of times.
7. Require every `BOOT0` sample to match.
8. Require every `BOOT1` sample to match.
9. Reject any sample equal to `0xffffffff`.
10. Decode only after stability checks pass.

The initial repeat count is the named diagnostic constant
`kIdentityReadSampleCount` with value `3`: one initial pair plus two repeated
comparisons. Reads have no inserted delay and a mismatch fails immediately.
This is a bounded consistency check selected by project policy, not a hardware
timeout or a recovery retry.

No retry loop may continue indefinitely. A mismatch fails Gate B without
writing the device or resetting the PCI link.

### 11.2 Endianness Rule

Apple Silicon and the PCIe NVIDIA register interface are expected to operate
little-endian, but the implementation must validate this through the supported
read accessor and known `BOOT0` encoding.

Nouveau may write `BOOT1` to switch GPU MMIO endianness on historical big-
endian hosts. This project must not copy that write. If the read value cannot be
decoded as a supported Turing chipset, startup fails as `identity-invalid`.

### 11.3 Turing Decode

For modern `BOOT0` values, Nouveau derives:

```text
chipset = (BOOT0 & 0x1ff00000) >> 20
chipRevision = BOOT0 & 0x000000ff
```

The first milestone accepts only:

| Chipset | Name |
| ---: | --- |
| `0x162` | TU102 |
| `0x164` | TU104 |
| `0x166` | TU106 |
| `0x167` | TU117 |
| `0x168` | TU116 |

References:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/engine/device/base.c`,
  `nvkm_device_ctor`
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/engine/device/base.c`,
  `nv162_chipset` through `nv168_chipset`

An unknown NVIDIA chipset is reported accurately and rejected. There is no
development override equivalent to Nouveau's `NvChipset` option.

### 11.4 PCI and BOOT0 Cross-Check

The decoded chipset must be cross-checked against a project-owned supported
device table keyed by PCI device ID. That table is generated from reviewed
entries, not copied wholesale from a changing upstream list.

Each entry contains:

- PCI device ID.
- Expected chipset.
- Optional subsystem restrictions.
- Human-readable product family.
- Evidence source and source commit.
- Hardware-verification status.

If PCI identity and `BOOT0` disagree, startup fails. The driver must preserve
both values in the diagnostic error record without attempting an override.

The project-owned table is implemented in `kext/device/SupportedDevices.*`. The
`Bar0Identity` snapshot validation requires the PCI device ID to match a table
entry and the decoded chipset to equal the entry's expected chipset. The current
entries cover the RTX 2080 (TU104) with exact source references and empty
subsystem restrictions; entries are marked not hardware-verified until Gate B
passes. Unknown device IDs fail closed.

## 12. Unified Shutdown Model

All shutdown initiators enter one serialized `shutdown()` implementation.
Callers provide a typed reason, but do not implement their own cleanup order.

Initial shutdown reasons are:

- Startup failure.
- Normal `stop()`.
- Provider `willTerminate()` notification.
- Provider `didTerminate()` completion.
- System power-off.
- System restart.
- Internal invariant failure.

The first caller changes the state to `Stopping` and records the reason. Later
callers observe that shutdown is already in progress or complete and perform no
duplicate hardware action.

### 12.1 Shutdown Entry Rules

Before releasing resources, `shutdown()` must:

1. Prevent new diagnostic clients from opening.
2. Reject new diagnostic operations with a deterministic offline error.
3. Mark the current diagnostic snapshot as no longer live.
4. Wait only for bounded in-flight diagnostic reads that do not access hardware
   after snapshot capture.
5. Enter `Quiesced` after no client path can reach the provider or BAR0 map.

Gate A/B has no GPU work, DMA, interrupt, or firmware activity to drain. Later
documents must extend the quiesce stage before changing the resource-release
order below.

### 12.2 Resource Release Order

Release resources in reverse acquisition order:

1. Withdraw or terminate the diagnostic service interface.
2. Release the immutable diagnostic snapshot.
3. Release the BAR0 `MmioRegion` and its `IOMemoryMap`.
4. Apply the Memory Space shutdown policy.
5. Verify Bus Master remains disabled.
6. Remove and release the command gate.
7. Release the work loop.
8. Close the `IOPCIDevice` provider if opened by this service.
9. Clear the provider wrapper's non-owning reference.
10. Balance `super::start()` with `super::stop()` when required by the caller.

After project-owned resources have been released, state becomes
`ResourcesReleased`. The outer IOKit lifecycle method then establishes
`Stopped` after completing its superclass obligation.

### 12.3 Memory Space Shutdown Policy

The first implementation records whether Memory Space was enabled when the
provider was opened.

Policy:

- If this driver changed Memory Space from disabled to enabled, disable it after
  unmapping BAR0.
- If Memory Space was already enabled, leave it enabled unless target-hardware
  evidence shows that doing so is unsafe.
- Never change Memory Space before releasing the BAR0 mapping.
- Never restore the complete original PCI command register.
- Always verify Bus Master remains disabled after changing Memory Space.

Leaving a previously enabled Memory Space response active does not authorize
another driver to use the device. Provider ownership and IOKit termination are
separate concerns.

### 12.4 Bus Master Shutdown Policy

Bus Master is never restored by Gate A/B code.

Reasons:

- The project has not initialized the GPU or established a known idle state.
- No prior owner's DMA mappings or command queues are known to remain valid.
- Restoring the bit could allow unknown GPU state to issue transactions.

The shutdown snapshot records that Bus Master was intentionally left disabled.
This policy may change only in a later power-management or handoff plan backed
by source and hardware evidence.

## 13. IOKit Lifecycle Methods

### 13.1 `start()` Failure

`start()` uses one failure exit after `super::start()` succeeds:

```text
perform current acquisition step
  -> on success, advance state
  -> on failure, preserve first error
  -> call shutdown(StartupFailure)
  -> call super::stop(provider)
  -> return false
```

The actual C++ implementation may use structured early returns, but all paths
must converge on the same cleanup semantics. It must not use C++ exceptions.

### 13.2 `stop()`

`stop(provider)` must:

1. Call `shutdown(NormalStop)`.
2. Confirm no project-owned resource remains.
3. Call `super::stop(provider)` exactly once for this lifecycle.
4. Set the final state to `Stopped`.

The superclass call follows project cleanup so no project code accesses a
provider after superclass teardown begins.

### 13.3 `willTerminate()`

`willTerminate(provider, options)` is an early notification that the provider
is leaving. It must:

- Begin `shutdown(ProviderTermination)`.
- Make the service unavailable to clients.
- Avoid blocking indefinitely.
- Delegate to the superclass implementation.

Gate A/B has no asynchronous GPU work, so it must not defer termination.

### 13.4 `didTerminate()`

`didTerminate(provider, options, defer)` must:

- Re-enter the idempotent shutdown path.
- Leave `defer` false for Gate A/B.
- Delegate to the superclass implementation.

A provider termination arriving during failed startup must not double-close the
provider or double-release BAR0.

### 13.5 `systemWillShutdown()`

For power-off or restart, the service must:

- Begin shutdown immediately.
- Leave Bus Master disabled.
- Avoid reset or firmware operations.
- Call the superclass implementation after local quiesce.

Sleep and wake are not supported by this milestone. If the operating system
requests a power transition that cannot be safely handled, the service must be
treated as offline on resume rather than assuming BAR mappings and device state
remain valid.

### 13.6 `free()`

`free()` is a final assertion and release path, not the normal hardware
shutdown path.

It must tolerate an object that failed before `start()`, but for a started
object it should assert or log in development builds if any of these remain:

- Open provider ownership.
- BAR0 mapping.
- Work-loop event sources.
- Work loop.
- Diagnostic snapshot.

It then releases construction-time objects and calls `super::free()`.

## 14. Partial-Initialization Matrix

The implementation and mock tests must cover failure after every acquisition.

| Highest reached state | Required cleanup |
| --- | --- |
| `Constructed` | Construction-only objects |
| `SuperStarted` | `super::stop()` |
| `ProviderValidated` | Clear wrapper reference, `super::stop()` |
| `ProviderOpened` | Close provider, `super::stop()` |
| `WorkLoopReady` | Remove event sources, release gate/work loop, close provider |
| `BusMasterDisabled` | Keep Bus Master disabled, then release platform objects |
| `PciSnapshotReady` | Release snapshot data, keep Bus Master disabled |
| `MemorySpaceEnabled` | Restore Memory Space according to policy |
| `Bar0Mapped` | Release map before changing Memory Space |
| `IdentityKnown` | Release identity/snapshot, then BAR0 |
| `DiagnosticReady` | Block clients, release snapshot, then hardware resources |
| `Registered` | Withdraw service, block clients, then normal reverse cleanup |

Each row requires at least one injected failure test and one repeated-shutdown
test.

## 15. Ownership Ledger

The service keeps an auditable ownership ledger. It is internal state, not a
client ABI.

Required entries:

- Whether `super::start()` succeeded.
- Whether the provider was opened by this service.
- Whether the work loop was created.
- Whether the command gate was created and attached.
- Whether Bus Master disable was verified.
- Original Memory Space state.
- Whether this driver enabled Memory Space.
- Whether BAR0 is mapped.
- Whether a diagnostic snapshot is installed.
- Whether `registerService()` was called.
- Whether shutdown has started and completed.

The typed lifecycle state defines legal transitions. The ownership ledger
records cleanup obligations. They are deliberately separate: state says what
the device achieved, while the ledger says what must be released.

## 16. Error Preservation

The first meaningful startup or shutdown error is preserved as the primary
error. Cleanup continues and may add bounded secondary error records.

Rules:

- A cleanup error never overwrites the startup root cause.
- Repeated identical cleanup errors increment a counter instead of flooding the
  kernel log.
- Failure records contain lifecycle state and stable event ID.
- Failure records do not contain kernel or physical addresses.
- A BAR read returning `0xffffffff` is reported as possible device removal or
  inaccessible MMIO, not automatically as a specific hardware fault.
- Provider close and superclass cleanup still run after an MMIO failure.

If cleanup cannot verify Bus Master is disabled, the event is fatal and must be
prominently recorded. The driver still releases CPU-side objects but must not
claim the device reached a safe stopped state.

## 17. Bring-Up Modes

The Kext supports three explicit development personalities or build-time modes.
They share the same code and state machine, but stop at different gates.

### 17.1 `LifecycleOnly`

Purpose:

- Validate Kext matching, superclass lifecycle, provider ownership, work-loop
  creation, service publication, client discovery, stop, and unload.

Restrictions:

- Do not change PCI command bits.
- Do not inspect BAR descriptors.
- Do not map MMIO.
- Do not publish hardware identity beyond provider registry properties already
  available to IOKit matching.

Ready state:

- `DiagnosticReady` with lifecycle-only capability.

This mode is the first hardware test and the default for a newly selected macOS
or KDK version.

### 17.2 `PciSnapshot`

Purpose:

- Validate PCI ownership, Bus Master disable, bounded config-space reads,
  capability parsing, and provider-supplied BAR inventory.

Restrictions:

- Do not enable Memory Space if it was initially disabled.
- Do not map BAR0.
- Do not configure capabilities.

Ready state:

- `PciSnapshotReady`, then a mode-specific diagnostic-ready state.

### 17.3 `Bar0Identity`

Purpose:

- Validate Memory Space control, BAR0 mapping, checked MMIO reads, stable
  `BOOT0`/`BOOT1`, and Turing identity decoding.

Restrictions:

- Use only the Gate B register allowlist.
- Keep Bus Master disabled.
- Do not configure interrupts or firmware.

Ready state:

- `DiagnosticReady` after `IdentityKnown`.

### 17.4 Mode Selection

Mode selection must not be accepted from an unprivileged UserClient call.
Allowed selection mechanisms are:

- Separate development personalities with explicit names.
- A development-only signed Kext build setting.
- A documented boot argument available only in non-release builds.

Release-like builds default to the least capable supported mode. Unknown values
must fail closed to `LifecycleOnly`.

## 18. Minimal Diagnostic ABI

Gate A/B requires a small read-only diagnostic ABI so tests do not parse kernel
logs as their primary data source.

The ABI exposes only:

- Protocol version query.
- Immutable diagnostic snapshot query.
- Driver-state query.
- No-op connection health check.

It does not expose:

- MMIO read or write selectors.
- PCI config read or write selectors.
- BAR mapping.
- DMA allocation.
- Interrupt configuration.
- Firmware upload.
- Reset.
- Arbitrary registry properties.

### 18.1 Common Header

Every request and response begins with:

```c
struct DiagnosticHeader {
    uint32_t size;
    uint16_t version;
    uint16_t reserved0;
};
```

Rules:

- `size` must exactly cover the minimum known version and may include only
  defined extension bytes.
- `version` is checked before accessing later fields.
- Reserved fields and extension bytes must be zero on input.
- Output structures are zero-initialized before fields are assigned.
- Native arm64 and Rosetta x86_64 layouts must be statically asserted.

The final ABI structures belong in `shared/abi/DiagnosticAbi.h` and contain no
IOKit, C++, pointer-sized, or compiler-dependent types.

### 18.2 Snapshot Consistency

Clients never cause a fresh hardware read. A query copies the current immutable
snapshot generated by the serialized startup path.

This guarantees:

- User calls cannot race BAR0 teardown.
- A stalled client cannot hold the provider open through a hardware operation.
- Repeated queries return one internally consistent state.
- MMIO remains unreachable from UserClient parsing code.

## 19. Stable Event IDs

Gate A/B uses stable numeric event IDs. Human-readable text may change, but IDs
and machine-readable fields remain stable within the diagnostic ABI version.

Initial event groups:

| Range | Category |
| --- | --- |
| `0x0100-0x01ff` | Lifecycle transitions |
| `0x0200-0x02ff` | Provider ownership |
| `0x0300-0x03ff` | PCI command and snapshot |
| `0x0400-0x04ff` | BAR inventory and mapping |
| `0x0500-0x05ff` | Identity reads and decoding |
| `0x0600-0x06ff` | Shutdown and cleanup |
| `0x0700-0x07ff` | Diagnostic ABI validation |

Required named events include:

- Start entered and completed.
- Provider validation failed.
- Provider open failed.
- Bus Master observed enabled.
- Bus Master disable verified or failed.
- PCI snapshot completed or rejected.
- Memory Space enable verified or failed.
- BAR0 map completed or failed.
- Identity read unstable.
- Device read returned all ones.
- Chipset unsupported.
- PCI/BOOT0 identity mismatch.
- Service registered.
- Shutdown entered and completed.
- BAR0 unmapped.
- Provider closed.
- Cleanup could not verify Bus Master disabled.

Normal logs identify the device by PCI BDF and vendor/device IDs. They must not
include physical BAR addresses or kernel virtual addresses.

## 20. Required Test Programs

The phase is incomplete until the following test sources exist, even if target
hardware execution is deferred.

### 20.1 Host Test: Device State

Program or test target:

`tests/host/DeviceStateTests.cpp`

Coverage:

- Every legal startup transition.
- Rejection of skipped or backward transitions.
- Transition from every active state to `Stopping`.
- Repeated shutdown entry.
- Separation of failure information from ownership state.

### 20.2 Host Test: Identity Decoder

Program or test target:

`tests/host/DeviceIdentityTests.cpp`

`tests/host/SupportedDeviceTests.cpp`

Coverage:

- TU102, TU104, TU106, TU117, and TU116 `BOOT0` decoding.
- Chip revision extraction.
- Unknown chipset rejection.
- `0xffffffff` rejection.
- PCI/BOOT0 agreement and mismatch.
- Raw input retained without unsafe string formatting.
- Supported-device table lookup, chipset agreement, and every mismatch
  classification (vendor, not-supported, subsystem, chipset, decode, and
  self-consistency).

Test vectors must cite the upstream function and source commit from which the
bit layout was derived. Synthetic values are permitted when clearly labeled.

The current synthetic vectors cite fixed Nouveau commit
`b643e495ae92e2aa75a54c557a756e02f049781d`,
`drivers/gpu/drm/nouveau/nvkm/engine/device/base.c`, `nvkm_device_ctor`, and the
Turing chipset switch in the same function.

### 20.3 Host Test: PCI Snapshot Validation

Program or test target:

`tests/host/PciSnapshotValidationTests.cpp`

Coverage:

- Valid standard and extended capability chains.
- Zero next pointers.
- Self-referential and cyclic lists.
- Misaligned pointers.
- Truncated headers.
- Unknown capabilities.
- Command-bit before/after mask validation.
- BAR length arithmetic overflow.

`tests/host/PciSnapshotFuzzTests.cpp` additionally performs a bounded,
deterministic 10,000-iteration parser fuzz run. The extended-header decode is
source-confirmed against fixed IOPCIFamily
`IOPCIConfigurator.cpp`, `IOPCIConfigurator::findPCICapability`.

### 20.3.1 Host Test: Diagnostic ABI

Program or test targets:

- `tests/host/DiagnosticAbiTests.cpp`
- `tests/host/DiagnosticAbiCTests.c`
- `tests/host/DiagnosticAbiFuzzTests.cpp`

Coverage:

- C++17 and C11 structure sizes and field offsets.
- Standard-layout and trivially-copyable C++ representation.
- Zero initialization of all reserved fields.
- Stable values for representative event IDs.
- Wrong version, short/oversized input, size mismatch, non-zero reserved fields,
  invalid mode or lifecycle state, null input, and unaligned input.
- A deterministic 10,000-iteration malformed-header fuzz run using seed
  `0xa61b1f02`.

These native host tests do not replace the required arm64 macOS and Rosetta
x86_64 ABI conformance runs.

### 20.3.2 Host Test: Immutable Diagnostic Snapshot and Event State

Program or test target:

`tests/host/DiagnosticSnapshotTests.cpp`

Coverage:

- `DiagnosticEventState` transition/error classification and rejection of
  unknown or misclassified event IDs.
- First-error preservation and saturating suppressed-error counting.
- `DiagnosticSnapshotBuilder` construction for all three modes, with event
  state, command sequence, identity, BAR0 length, and build ID.
- Failed construction never modifies the caller's output object.
- `DiagnosticSnapshotStore` publish/query/replace/release/withdraw lifecycle.
- Replacement keeps prior published data when a new snapshot is rejected.
- The published copy is immutable; later controller events do not change it.
- `withdraw()` makes the store permanently offline.
- Generation overflow fails closed.

The portable `StartupController` passes its frozen `DiagnosticEventSnapshot` to
`StartupPlatform::publishDiagnosticSnapshot()` at the target `DiagnosticReady`
state. Events recorded after publication (`ServiceRegistered`,
`StartCompleted`, shutdown events) never mutate the already-published snapshot;
a later phase may replace the snapshot as one unit if the ABI requires it.

### 20.3.3 Host Test: Read-Only Diagnostic Protocol Dispatch

Program or test targets:

- `tests/host/DiagnosticProtocolTests.cpp`
- `tests/host/DiagnosticProtocolFuzzTests.cpp`
- `tests/host/ProtocolAbiCTests.c`

Coverage:

- C++17 and C11 request/response structure sizes and offsets.
- Protocol version query, snapshot query, driver-state query, and no-op health
  check through both typed handlers and the raw-buffer `dispatch()`.
- Unknown selector, truncated request, wrong version, size mismatch, non-zero
  reserved fields, null input, and insufficient response capacity.
- Misaligned and oversized request buffers.
- Repeated queries return identical immutable data; dispatch never mutates the
  store.
- Offline and not-published deterministic error statuses.
- A deterministic 20,000-iteration dispatch fuzz run using seed `0x5eedcafe`.

The four selectors and the request/response structures live in
`shared/abi/ProtocolAbi.h`. The dispatch core in `kext/diagnostics/
DiagnosticProtocol.*` contains no IOKit dependency. A future
`IOUserClient::externalMethod()` only marshals KDK-checked structures into
`dispatch()` and copies the typed response back.

### 20.4 Mock Test: Startup and Cleanup

Program or test target:

`tests/mock/StartupCleanupTests.cpp`

`tests/mock/StartupControllerTests.cpp`

The mock provider injects failure after every acquisition step. For each point,
the test verifies:

- Reverse release order.
- Exactly one provider close.
- Exactly one BAR0 unmap when mapped.
- No BAR0 unmap when mapping failed.
- Correct Memory Space policy.
- No Bus Master restoration.
- Repeated shutdown is harmless.
- The first error is preserved.
- Superclass balancing is requested correctly by the outer lifecycle path.

The controller test additionally runs all three modes through the same portable
acquisition sequence. It verifies exact cleanup traces for every acquisition
failure, every cleanup-action failure, dependency-aware continuation, retry of
retained obligations, the unsafe `ResourcesReleased` result after Bus Master
verification failure, and preservation of the original startup error.

### 20.5 Hardware Tool: `gpu-lifecycle-test`

Purpose:

- Exercise `LifecycleOnly` mode repeatedly.

Required options:

```text
--iterations <bounded-count>
--timeout-ms <bounded-timeout>
--json <output-path>
--seed <value>
```

Required checks:

- Discover exactly the expected service.
- Open, query protocol, health-check, and close.
- Verify lifecycle-only mode reports no MMIO identity.
- Repeat client connect/disconnect.
- Exit cleanly on signal.

Kext load and unload may require a separate privileged harness because modern
macOS Kext activation can require an Auxiliary Kernel Collection update and
reboot. The tool must not pretend that opening and closing a UserClient unloads
the Kext.

### 20.6 Hardware Tool: `gpu-pci-snapshot`

Purpose:

- Query the immutable `PciSnapshot` result.

Required output:

- Driver build and ABI versions.
- Test seed and timestamp.
- PCI BDF and sanitized identity.
- Command-register state transitions.
- Capability-presence flags.
- BAR lengths and attributes without addresses.
- Current lifecycle state and event IDs.
- Human-readable summary and JSON record.

Negative tests:

- Wrong ABI version.
- Short and oversized structures.
- Non-zero reserved fields.
- Unauthorized client identity, if entitlement checks are active.

### 20.7 Hardware Tool: `gpu-bar0-identity`

Purpose:

- Verify the immutable Gate B identity snapshot.

Required checks:

- Mode is `Bar0Identity`.
- Bus Master is reported disabled.
- `BOOT0` and `BOOT1` passed stable-read validation.
- Chipset is one approved Turing value.
- PCI device table and `BOOT0` agree.
- No unsupported capability is advertised.

The tool does not request a new MMIO read and has no raw-register selector.

### 20.8 Mock Test: Real Service, Adapter, and Platform Wrapper

Program or test targets:

- `tests/mock/NvidiaGpuServiceTests.cpp`
- `tests/mock/PciDeviceTests.cpp`
- `tests/mock/MmioRegionTests.cpp`

These tests compile the real IOKit-coupled Kext sources
(`kext/NvidiaGpuService.cpp`, `kext/platform/KextStartupPlatform.cpp`,
`kext/platform/PciDevice.cpp`, `kext/platform/MmioRegion.cpp`) against the
mock-only IOKit shim under `kext/shim` and run the actual classes, not a
parallel reimplementation. The shim is a compile/link stand-in for host testing
only: it implements the smallest IOKit surface the Kext sources use, maps each
declaration to a pinned local reference, and records every declaration as an
unverified KDK API candidate in `docs/05` Section 9. It must never be confused
with, or substituted for, the target KDK headers.

Coverage:

- `NvidiaGpuServiceTests`: the `LifecycleOnly` startup path reaches
  `Registered` and publishes a valid immutable snapshot (mode, state, build ID,
  and frozen event tail); provider validation rejects a non-PCI provider and
  null; open, work-loop creation, command-gate creation, and
  `addEventSource` failures each fail startup with exact reverse cleanup;
  `stop`, `willTerminate`, `didTerminate`, `systemWillShutdown`, and `free`
  converge on the same unified shutdown; repeated shutdown is idempotent and
  releases each resource exactly once.
- `PciDeviceTests`: read-before-open returns `0xffff`, double-open is rejected,
  close is idempotent, and `setProvider` rebinds a default-constructed wrapper.
- `MmioRegionTests`: bounded reads of `BOOT0`/`BOOT1` succeed only at
  `Bar0Mapped`, and misaligned, out-of-bounds, and not-allowlisted offsets are
  rejected before any access; map release happens exactly once.

Shim factory hooks (`IOWorkLoop::workLoop` and `IOCommandGate::commandGate`)
are the only mock-only global state and are reset after each injected test.

The KDK adapter leaves the PCI command-mutation, BAR0 mapping, and identity
operations fail-closed (`kdkOperationUnavailable`) until the audits in
`docs/01` Section 26.3 and `docs/05` Section 9 are complete. The `LifecycleOnly`
path never reaches them.

## 21. Hardware Test Procedure

The first target-hardware sequence is strictly ordered:

1. Boot with the Kext disabled and capture the baseline IORegistry PCI entry.
2. Enable the `LifecycleOnly` personality.
3. Confirm Kext load, service match, client query, stop, and recovery boot path.
4. Enable the `PciSnapshot` personality.
5. Confirm Bus Master is disabled and the snapshot matches independent system
   PCI observations where available.
6. Power off fully before changing to `Bar0Identity` for the first time.
7. Enable `Bar0Identity`.
8. Run the identity tool with a bounded timeout.
9. Preserve kernel logs and JSON results.
10. Power off fully after the first successful or failed BAR0 test.

Do not hot-unplug the enclosure during these tests. Surprise-removal testing is
a later gate after interrupt and teardown behavior can be observed safely.

## 22. Acceptance Criteria

### Gate A

Gate A passes only when:

- `LifecycleOnly` compiles against the selected KDK with warnings treated as
  errors, except documented KDK exceptions.
- Host and mock lifecycle tests pass.
- The Kext starts and publishes only the diagnostic service.
- The lifecycle tool completes its bounded iterations.
- Client termination leaves no open connection or retained snapshot.
- Normal stop and provider termination use the same cleanup path.
- No MMIO mapping, DMA preparation, interrupt configuration, or firmware access
  occurs.

### Gate B

Gate B passes only when:

- PCI parser and identity host tests pass.
- Mock failure injection covers every acquisition state.
- Bus Master disable is verified before BAR0 access.
- BAR0 is the only mapped aperture.
- Only `BOOT0` and `BOOT1` are read.
- Repeated identity reads are stable.
- The chipset is an approved Turing target.
- PCI identity and `BOOT0` agree.
- Stop releases BAR0 before applying Memory Space policy.
- Bus Master remains disabled after stop.
- Diagnostic clients cannot request arbitrary PCI or MMIO access.
- Machine-readable test results and kernel logs are archived with source and
  Kext build versions.

Compilation, host tests, and mock tests do not constitute Gate B hardware
verification. The result must be labeled accurately.

## 23. Deferred Test Record

If hardware execution is unavailable, the implementation change must include a
record with this format:

```text
Test status: deferred
Command: <exact command>
Required host: <Mac model and Apple Silicon generation>
Required OS/KDK: <exact versions>
Required enclosure/GPU: <models and PCI IDs>
Kext mode: <LifecycleOnly|PciSnapshot|Bar0Identity>
Reason deferred: <specific reason>
Expected success: <bounded criteria>
Unverified risks: <specific remaining hardware assumptions>
```

Do not use "not tested" without this information.

## 24. Evidence Still Missing

The following must be resolved during implementation or hardware validation:

- Exact target macOS and KDK versions.
- Whether the selected KDK requires `setBusLeadEnable()` or the deprecated
  `setBusMasterEnable()` symbol for the project deployment target.
- The MMIO mapping options and ordering primitive supported by that KDK on
  Apple Silicon.
- The actual BAR inventory and assigned lengths through the chosen enclosure.
- Whether Memory Space is already enabled when the project driver opens the
  endpoint.
- Whether Bus Master is already enabled and whether disabling it is reflected
  immediately in config space.
- Stable `BOOT0` and `BOOT1` values for each target board.
- Which PCI device IDs and subsystem IDs are present on the first test board.
- Kext signing, approval, and AuxKC workflow for the selected macOS release.
- Whether another Apple service claims any related NVIDIA PCI function.

These are not permission to guess. Each item remains an explicit blocker for
the dependent implementation or acceptance claim.

## 25. Entry Conditions for the Next Phase

Interrupt and DMA planning may proceed after Gate B is implemented and at least
host-tested and mock-tested. Hardware implementation of interrupt or DMA paths
must wait until Gate B is hardware-verified on the exact enclosure and GPU.

The next plan must cover, in separate subphases:

- Interrupt allocation with GPU sources initially masked.
- Bounded top-level interrupt acknowledgement and storm protection.
- One kernel-owned `IODMACommand` mapping.
- Address-width, segment, alignment, and cache synchronization validation.
- Bus Master enable only after a prepared mapping and controlled hardware path
  exist.
- Reverse teardown with interrupts disabled and DMA stopped before mappings are
  released.

It must not add GSP, GPU VM, FIFO, or compute until interrupt and DMA diagnostics
have their own acceptance gates.

## 26. Basic GPU Initialization Feasibility

This section records what "basic GPU initialization" can mean with the current
evidence. It does not expand the Gate A/B MMIO allowlist or authorize a new
hardware write.

### 26.1 Readiness levels

The project must not use one unqualified `Initialized` state. The following
levels describe materially different results:

- `KextLifecycleReady`: the Kext matched, opened the provider, and established
  serialized lifecycle handling without changing a PCI command bit. This is
  the Gate A result.
- `PciAccessReady`: the bounded PCI snapshot completed and Bus Master was
  verified clear. Hardware feasibility depends on the target-KDK command-access
  audit.
- `PciIdentityReady`: BAR0 was mapped kernel-only, `BOOT0` and `BOOT1` were
  stable, and the Turing identity was approved. This is the Gate B result.
- `GfwProgressObservedComplete`: level-zero read was allowed and the GFW
  progress marker equaled `0xff`. The source path is known, but the complete
  target-hardware meaning is unverified.
- `ProviderReady`: a native provider was staged or GSP-RM reached queryable
  readiness. The native skeleton is not this state, and the GSP hardware path
  remains blocked.
- `MemoryReady`: VRAM and GPU VM map/unmap were verified. Gate F is not
  implemented.
- `EngineReady`: FIFO/channel and one engine executed bounded work. This belongs
  to Gate G or later, whose plan is not yet written.

`KextLifecycleReady` belongs to Gate A. `PciAccessReady` and
`PciIdentityReady` belong to Gate B. `GfwProgressObservedComplete` requires a
separately approved read-only plan amendment or sub-gate. The remaining levels
belong to later Gates.

### 26.2 Feasibility conclusion

With the current source audit, it is feasible to implement the pure lifecycle,
state, parser, and checked-MMIO structure of a Kext through
`PciIdentityReady`. Hardware PCI command changes remain conditional on the
target-KDK audit in Section 26.3:

- Match one explicitly approved NVIDIA Turing PCI function.
- Open the `IOPCIDevice` provider without seizing another owner.
- Create one work loop and command gate for lifecycle serialization.
- In `LifecycleOnly`, change no PCI command bit.
- In `PciSnapshot` and `Bar0Identity`, disable Bus Master and verify the command
  bit is clear through an approved target-KDK path.
- Capture a bounded PCI configuration snapshot.
- In `Bar0Identity`, enable PCI Memory Space only when the plan permits it, then
  verify both Memory Space set and Bus Master clear by configuration read-back.
- Map BAR0 kernel-only.
- Read only `BOOT0` and `BOOT1` through checked accessors.
- Confirm the PCI ID and decoded Turing chipset agree.
- Publish only a sanitized immutable diagnostic service.
- Stop through idempotent reverse-order cleanup.

This is a useful Kext bring-up milestone. On hardware it can prove that the
driver opened and identified the matched PCI function without itself enabling
Bus Master. It does not establish ownership of sibling functions, the upstream
bridge, enclosure, or firmware. It also does not prove that prior transactions
have drained or that board firmware, VRAM, interrupts, MMU, FIFO, copy, or
compute are ready.

The current workspace contains the Gate A/B Kext skeleton, portable core,
host/mock tests, deferred hardware-tool entry points, and a matching-KDK
arm64e bundle compile/link result. The portable core is host-tested and
mock-tested. The development personality remains disabled, and no hardware
result has been claimed. The Kext has not been signed, staged, loaded, or
hardware-tested.

### 26.3 Platform implementation evidence

The required Gate A/B platform operations have local public-source evidence:

- `xnu/iokit/IOKit/IOService.h` defines service start, stop, termination, open,
  and registration lifecycle.
- `iopcifamily/IOKit/pci/IOPCIDevice.h` defines configuration reads,
  `setMemoryEnable`, `setBusMasterEnable`, BAR descriptor lookup, and BAR
  mapping. The selected KDK may use `setBusLeadEnable` for Bus Master control.
- Those enable helpers return the previous bit state, not operation success.
  Every requested change therefore requires an independent configuration-space
  read-back.
- In the pinned IOPCIFamily source, `IOPCIDevice::setConfigBits` performs a
  32-bit read-modify-write at PCI offset `0x04`. That access includes the
  command halfword and adjacent status halfword. The implementation must inspect
  the selected KDK behavior and must not assume the helper changes only one bit
  without status-side effects.
- `iopcifamily/IOPCIDeviceMappedIO.cpp` uses little-endian accesses through an
  `IOMemoryMap` and calls `OSSynchronizeIO()` on non-x86 targets. Its
  `IOPCIDevice::ioRead32` offset is 16-bit and is not the planned full-width
  BAR0 accessor for later GFW offsets.
- `xnu/libkern/libkern/OSAtomic.h` describes `OSSynchronizeIO()` as ordering
  non-cached memory-mapped I/O.
- `xnu/osfmk/arm64/machine_routines.c` implements `OSSynchronizeIO()` as
  `dsb sy` on arm64.
- Nouveau's `nvkm_device_ctor` reads `BOOT0` and `BOOT1` before selecting the
  chipset implementation.

These sources establish that the Kext architecture can be written. They do not
establish that the selected Apple Silicon Mac exposes the external GPU function
with the required ownership, BAR assignment, and Kext policy.

The target-KDK command-access wrapper must record:

- The exact API or direct configuration method used.
- Whether it writes 16 or 32 bits at command offset `0x04`.
- How write-one-to-clear status bits are protected.
- The command and status values before and after the operation.
- A fatal failure if the requested command bit cannot be verified.

Clearing Bus Master prevents the matched function from issuing new bus-master
requests; it does not prove old requests have drained. NVIDIA's Turing reset
preconditioning clears Bus Master and then separately waits for PCIe
Transactions Pending to clear. Gates A/B do not implement that wait as a claim
of GPU quiescence, because they have no proven ownership of prior GPU execution.
They must retain the narrower claim already defined in Step 5.

### 26.4 Turing board-firmware prerequisite

Turing full device initialization assumes that an earlier board-firmware stage
has completed.

Source-confirmed observations:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/devinit/tu102.c`,
  `tu102_devinit_wait`, polls BAR0 offsets `0x00118128` and `0x00118234`.
- `tu102_devinit_post` only calls that wait function. It does not execute a
  Turing cold-POST or recovery sequence.
- The function invoked by device preinit is the generic `nvkm_devinit_post`
  wrapper. After the Turing wait, that wrapper calls `nvkm_devinit_disable`.
  Turing selects `gm107_devinit_disable`, which may disable copy or display
  engines. Therefore the complete Nouveau devinit-post stage is not a read-only
  diagnostic even though `tu102_devinit_post` itself only waits.
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/engine/device/base.c`,
  `nvkm_device_preinit`, requires `nvkm_devinit_post` to succeed before topology
  parsing and framebuffer-memory unlock.
- `nvidia-open/src/common/inc/swref/published/turing/tu102/dev_gc6_island.h`
  names `0x00118128` as the secure scratch group 05 privilege-level mask and
  `0x00118234` as secure scratch group 05 element zero.
- The corresponding Turing addendum defines the low eight bits of
  `0x00118234` as GFW boot progress and `0xff` as completed.
- `nvidia-open/src/nvidia/src/kernel/gpu/arch/turing/kern_gpu_tu102.c`,
  `_gpuIsGfwBootCompleted_TU102`, first requires level-zero read access and then
  checks for progress `0xff`.
- `gpuWaitForGfwBootComplete_TU102` waits for both GSP Falcon halt and the GFW
  completion value.
- `nvidia-open/src/nvidia/src/kernel/gpu/bif/arch/turing/kernel_bif_tu102.c`
  uses that wait after function-level reset only in its GSP-client path. Other
  configurations return not-supported before the same failure log.

The evidence supports a read-only observation of the GFW progress marker. It
does not independently prove completion of every VBIOS action, memory-training
step, devinit side effect, or engine prerequisite, and it does not support the
Kext actively repairing an incomplete startup.

On the first target, these cases must remain distinct:

- `ProgressComplete`: level-zero read is permitted and progress is `0xff`.
- `ProgressIncomplete`: the field is readable and a non-complete progress value
  is observed.
- `Unobservable`: privilege-level state does not permit the progress read.
- `TransportFailure`: BAR access indicates disconnect or PCIe failure.
- `Inconsistent`: liveness or repeated observations disagree beyond the
  permitted advancing-progress model.

`Unobservable` must not be reported as `ProgressIncomplete`. None of
`ProgressIncomplete`, `Unobservable`, `TransportFailure`, or `Inconsistent`
permits an undocumented reset, ROM execution, or firmware write.

### 26.5 Why complete Nouveau initialization cannot be the first Kext step

The project must not treat `nvkm_device_init()` as a portable basic-init helper.
The inspected Nouveau path:

1. Preinitializes every constructed subdevice.
2. Waits for devinit/GFW completion.
3. Parses hardware topology.
4. Unlocks framebuffer memory.
5. Finishes the device and then rearms interrupts.
6. Initializes every subdevice and engine.
7. Enables ACPI and thermal clock-gating integration.

References:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/engine/device/base.c`,
  `nvkm_device_preinit`, `nvkm_device_init`, and `nvkm_device_fini`
- The same file, `nv162_chipset` through `nv168_chipset`, which register BAR,
  BIOS, devinit, framebuffer, GSP, instance memory, MMU, PMU, thermal, FIFO,
  graphics, copy, display, and security components for Turing.

Porting that aggregate sequence into `IOService::start()` would violate the
current staged plan by mixing unverified interrupts, firmware, VRAM, MMU, FIFO,
power, display, and teardown behavior. Each component must remain behind its
own Gate and standalone diagnostic.

### 26.6 Go and no-go decision

Current decision:

- Go: write pure Gate A/B types, parsers, mocks, and tests. They require no
  target KPI or hardware assumption.
- Conditional go: write target Kext platform code after selecting the exact
  macOS and KDK required by Section 1.
- No-go in this workspace: compile the Kext. The current Linux environment has
  no selected macOS/KDK toolchain.
- Conditional go: sign, approve, and load the Kext after fixing the exact Mac,
  signing identity, Reduced Security, and AuxKC workflow.
- Conditional go: claim `PciIdentityReady` only after stable BAR0 reads on the
  selected enclosure and board.
- Plan first: add the read-only GFW progress observation because its registers
  are outside the Gate B allowlist.
- No-go: actively POST or recover an incomplete board. No Apple Silicon Turing
  POST, FLR, bridge hot reset, warm reset, or power-cycle recovery path is
  approved.
- No-go: boot GSP-RM from `start()` because Gate C/D/E prerequisites and GSP
  fields remain unresolved.
- No-go: initialize VRAM, MMU, FIFO, copy, or compute from `start()`. Gates F-H
  own those operations and none is hardware-verified.
- No-go: register a display or Metal service. It is an explicit architecture
  non-goal.

The practical answer is therefore:

> The Gate A/B architecture and host-testable logic are implementable now.
> Hardware PCI/BAR0 initialization is conditionally implementable after target
> KDK and command-access validation. A claim that the GPU itself is functionally
> initialized is not yet supported.

The reset no-go covers distinct mechanisms, not one generic reset:

- Function-level reset affects the selected PCI function but requires Turing
  preconditioning, transaction drain, configuration restore, and firmware
  readiness checks.
- IOPCIFamily hot reset asserts secondary-bus reset through the upstream bridge
  and may affect sibling devices behind that bridge.
- Warm reset is platform-specific and may use PERST#.
- A cold reset requires actual enclosure/device power removal between the warm
  reset phases; a macOS reboot or Kext reload is not a cold power cycle.

None is permitted until its topology impact, teardown, and recovery behavior is
separately planned and hardware-verified.

### 26.7 Candidate read-only board-readiness diagnostic

After Gate B is hardware-verified, a separate plan may define a
`GfwProgressObservation` personality. It must remain read-only and must not be
silently added to the existing `Bar0Identity` personality.

Candidate allowlist additions:

| Name | BAR0 offset | Width | Project access | Purpose |
| --- | ---: | ---: | --- | --- |
| GFW privilege mask | `0x00118128` | 32 bits | Read-only | Progress visibility |
| GFW boot progress | `0x00118234` | 32 bits | Read-only | Completion marker |

The published hardware registers are write-capable. `Read-only` in this table is
the project's allowlist policy, not a hardware-register property.

Required behavior:

- Bus Master remains disabled.
- Use the checked full-width `MmioRegion` BAR offset, not the 16-bit
  `IOPCIDevice::ioRead32` interface.
- No polling timeout is selected before target measurements exist.
- The first diagnostic may take a bounded fixed number of snapshots rather than
  wait for completion.
- Validate PCI vendor/device identity and a stable non-`0xffffffff` `BOOT0`
  immediately before and after the candidate reads.
- Reject `0xffffffff` for either candidate register as transport failure or an
  inconsistent observation; all-one values must never produce completion.
- Values must be stable enough for the stated observation, but progress is
  allowed to advance between snapshots.
- No write attempts to lower privilege, restart GFW, execute a VBIOS script, or
  reset the function.
- The result is `ProgressComplete`, `ProgressIncomplete`, `Unobservable`,
  `TransportFailure`, or `Inconsistent`, never a generic boolean.
- Raw register values remain in privileged diagnostics and are not exposed to a
  normal production client.

This diagnostic establishes only whether the source-defined GFW progress marker
was observable and complete. It does not observe the GSP Falcon halt condition
required by NVIDIA's stronger `gpuWaitForGfwBootComplete_TU102` path and does not
by itself authorize GSP, VRAM, MMU, FIFO, or engine initialization.

### 26.8 Recommended implementation sequence

The smallest correct implementation order is:

1. Select one Mac model, macOS build, matching KDK, enclosure, GPU board, PCI
   device ID, and subsystem ID.
2. Create only the Gate A/B repository skeleton from Section 4.
3. Implement pure host types, state transitions, PCI snapshot validation, and
   `BOOT0`/`BOOT1` decoding tests first.
4. Implement a mock `PciDevice` and failure injection for every acquisition
   state.
5. Implement `LifecycleOnly` without any BAR map.
6. Implement `PciSnapshot` with Bus Master disabled.
7. Implement `Bar0Identity` with only `BOOT0` and `BOOT1` reads.
8. Compile and sign for the selected KDK.
9. Hardware-verify Gate A, then Gate B, with a cold power cycle between first
   personality changes.
10. If Gate B passes, write and approve the GFW progress observation plan.
11. Use `ProgressComplete` only as one prerequisite for later planning; proceed
   to Gate C/D hardware diagnostics only under their own approved conditions.

If the result is `ProgressIncomplete`, `Unobservable`, `TransportFailure`, or
`Inconsistent`, stop. Do not reinterpret a successful `BOOT0` read as proof
that later engines are initialized.

### 26.9 Basic-init acceptance language

The first Kext implementation may report only these results:

- `compiled`: the Gate A/B Kext built against the recorded KDK.
- `host-tested`: pure state, parser, and identity tests passed.
- `mock-tested`: startup and cleanup failure injection passed.
- `KextLifecycleReady`: Gate A passed on the recorded hardware.
- `PciAccessReady`: the Gate B PCI snapshot and command-bit checks passed.
- `PciIdentityReady`: Gate B passed on the recorded hardware.
- `GfwProgressObservedComplete`: the later read-only observation returned
  `ProgressComplete` with valid liveness checks.

It must not report `GPU initialized`, `device ready`, `firmware ready`, or
`compute ready` for a Gate A/B result. Those phrases incorrectly imply later
hardware state.

### 26.10 Remaining blockers

Before the first hardware implementation can be called viable end to end, the
project still needs:

- Exact target Mac, macOS, KDK, enclosure, GPU, VBIOS, and PCI identities.
- Confirmation that the NVIDIA function appears in IORegistry with assigned
  BAR0 memory.
- Confirmation that no Apple service owns the function and that `open(this)`
  succeeds without seizure.
- Kext signing, approval, Reduced Security, AuxKC, reboot, and recoveryOS
  procedures.
- Target-KDK confirmation of Bus Master and MMIO mapping APIs.
- Hardware evidence that Bus Master clears and remains clear.
- Hardware evidence that Memory Space can be enabled without disturbing the
  Thunderbolt topology.
- Stable `BOOT0` and `BOOT1` captures.
- A separately approved and hardware-tested GFW progress observation.
- A stop and provider-termination test that releases BAR0 before applying the
  final Memory Space policy.

Failure to resolve any item blocks the dependent hardware claim, not the host
implementation of unrelated pure logic.
