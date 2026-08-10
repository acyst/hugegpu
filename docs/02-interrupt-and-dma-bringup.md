# Interrupt and DMA Bring-Up

## Part 3: Gates C and D

Status: implementation plan, complete for Gates C and D design scope

This document defines the second hardware milestone after
`docs/01-kext-skeleton-and-startup.md`.

It covers:

- Allocating one PCI interrupt source while GPU interrupt sources remain
  masked.
- Proving that interrupt delivery can be enabled with GPU sources masked, then
  disabled and drained without an interrupt storm.
- Creating one kernel-owned Apple IOMMU mapping with `IODMACommand`.
- Validating DMA address width, segment count, segment length, alignment, and
  cache synchronization behavior.
- Establishing the conditions that a later copy-engine phase must satisfy before
  enabling PCI Bus Master for the first time.

It implements architecture Gates C and D:

- Gate C: one PCI interrupt source can be configured, enabled while approved GPU
  sources remain masked, disabled, and drained without a storm.
- Gate D: one kernel-owned Apple IOMMU mapping passes lifecycle and segment
  validation while Bus Master remains disabled.

This phase does not implement GSP, VRAM allocation, GPU page tables, FIFO,
channels, copy engines, compute engines, or user-provided memory.

## 1. Preconditions

Implementation may begin when:

- Gate A and Gate B code exists.
- Gate A and Gate B host and mock tests pass.
- The exact target macOS and KDK versions are fixed.
- The exact enclosure, GPU board, PCI IDs, and BAR inventory are recorded.
- `BOOT0` and `BOOT1` are stable on the target hardware.
- Bus Master disable is hardware-verified.
- BAR0 teardown is hardware-verified.
- The target KDK interrupt and `IODMACommand` APIs have been compiled in a
  minimal test Kext.

Hardware interrupt or DMA execution must not begin until Gate B is
hardware-verified on the exact target configuration.

## 2. Phase Separation

Gate C and Gate D are divided into strictly ordered subphases.

```text
C0  Interrupt objects only; event source disabled
C1  OS interrupt source enabled; GPU sources remain masked
C2  Bounded quiet-window and unexpected-callback isolation test
C3  Repeated disable, drain, and storm-protection validation

D0  Allocate wired kernel buffer; Bus Master disabled
D1  Prepare Apple IOMMU mapping; Bus Master disabled
D2  Validate generated IOVA segments; Bus Master disabled
D3  Complete and release the IOMMU mapping; Bus Master disabled

Deferred to the copy-engine plan:
X0  Initialize GPU memory and GPU virtual address mapping
X1  Initialize FIFO and a Turing GPFIFO channel
X2  Create a TURING_DMA_COPY_A engine object
X3  Enable Bus Master and execute one bounded copy
X4  Fence, stop, disable Bus Master, then release mappings
```

Passing an earlier subphase never grants permission to skip a later safety
check.

### 2.1 Plan Revision: Device DMA Deferred

The initial architecture expected Gate D to include a device DMA operation.
Local source review found no source-confirmed Turing DMA self-test that is safe
before GPU VM and FIFO initialization.

Evidence:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/engine/ce/tu102.c` exposes the
  Turing copy engine as class `TURING_DMA_COPY_A`.
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/engine/fifo/tu102.c` exposes the
  Turing channel as `TURING_CHANNEL_GPFIFO_A`.
- `linux-nouveau/drivers/gpu/drm/nouveau/nouveau_chan.c`,
  `nouveau_channel_ctor`, creates a VMM-backed channel, push buffer, USERD, and
  channel object before command submission.

The reviewed copy path therefore depends on later GPU VM, FIFO, channel, and
engine-object work. This document keeps Gate D host-side and leaves Bus Master
disabled. Device-side DMA validation moves to Gate G.

Migration and rollback impact:

- No code migration is required because implementation has not begun.
- D0-D2 designs remain valid and are renumbered D0-D3 after cleanup.
- Any future code that enables Bus Master in the Gate D diagnostic is a plan
  violation.
- If a different safe pre-FIFO DMA mechanism is later source-confirmed, the
  plan must be updated and separately reviewed before use.

### 2.2 Plan Revision: End-to-End GPU Interrupt Deferred

Local source review found that the available controlled Turing non-stall
interrupt is emitted through a GPFIFO command stream:

- `linux-nouveau/drivers/gpu/drm/nouveau/gv100_fence.c`,
  `gv100_fence_emit32`, writes a semaphore, executes a system membar, and emits
  `NVC36F_NON_STALL_INTERRUPT` through a channel push buffer.
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/engine/fifo/tu102.c`,
  `tu102_fifo_intr`, receives FIFO status bit `0x80000000`, acknowledges it,
  and notifies the FIFO non-stall event.

This path depends on GPU VM, FIFO, USERD, GPFIFO, a live channel, semaphore
memory, and command submission. It therefore belongs to Gate G with the first
copy and fence, not Gate C.

Gate C validates only OS interrupt infrastructure, a source-confirmed masked
GPU state, quiet delivery, disable, drain, and storm containment. It does not
claim end-to-end GPU interrupt acknowledgement.

Migration and rollback impact:

- No code migration is required because implementation has not begun.
- C2/C3 retain their lifecycle and fault-containment value without generating a
  GPU interrupt.
- Any future Gate C diagnostic that writes a trigger or acknowledgement
  register requires a plan update and separate source review.

## 3. Fixed Safety Boundary

The following rules apply to all Gate C/D work:

- BAR0 remains kernel-only.
- No arbitrary MMIO debug selector is added.
- No user memory is mapped for DMA.
- No pageable memory is used for the first DMA test.
- No CPU physical address is programmed into the GPU.
- Only addresses emitted by `IODMACommand` may be treated as device-visible.
- The DMA buffer remains prepared for the full interval in which the GPU may
  reference it.
- Bus Master is disabled by default and after every test.
- Bus Master is not enabled merely because an IOMMU mapping exists.
- Interrupt allocation does not enable GPU interrupt sources.
- An interrupt event source is disabled before hardware masks or BAR0 mappings
  are released.
- Unknown interrupt status is masked and rate-limited; it is not repeatedly
  retried without a bound.
- No reset is attempted as automatic recovery.
- No destructive or undocumented DMA test is inferred from a register name.
- No DMA operation is executed until its engine, registers, command format,
  completion condition, and shutdown sequence are source-confirmed.

## 4. Three Independent DMA States

The implementation must represent these as separate typed states:

### 4.1 Host mapping state

Answers whether the Kext owns a prepared Apple IOMMU mapping.

```text
NoBuffer
  -> BufferAllocated
  -> DescriptorAssigned
  -> MappingPrepared
  -> SegmentsValidated
  -> MappingCompleted
```

### 4.2 PCI transaction state

Answers whether the PCI function is permitted to initiate memory transactions.

```text
BusMasterDisabled
  -> BusMasterEnablePending
  -> BusMasterEnabled
  -> BusMasterDisablePending
  -> BusMasterDisabled
```

### 4.3 GPU DMA path state

Answers whether a specific GPU hardware path can reference the mapping.

```text
Unavailable
  -> SourceConfirmed
  -> Quiescent
  -> Programmed
  -> Running
  -> Completed
  -> Stopped
```

An IOMMU mapping does not imply Bus Master is enabled. Bus Master does not imply
the GPU DMA path is programmed. A programmed GPU path does not imply that the
mapping may be released.

## 5. Evidence Baseline

### 5.1 IOKit interrupt delivery

`IOInterruptEventSource` attaches to a provider interrupt source and delivers
its action on an `IOWorkLoop` in a serialized context. It is created disabled
and must be explicitly enabled.

Reference:

- `xnu/iokit/IOKit/IOInterruptEventSource.h`,
  `IOInterruptEventSource::interruptEventSource`
- `xnu/iokit/IOKit/IOInterruptEventSource.h`,
  `IOInterruptEventSource::enable`
- `xnu/iokit/IOKit/IOInterruptEventSource.h`,
  `IOInterruptEventSource::disable`

`IOPCIDevice::configureInterrupts()` can request legacy, MSI, or MSI-X
interrupts. The exact source index and available type must be confirmed on the
target KDK and hardware.

Reference:

- `iopcifamily/IOKit/pci/IOPCIDevice.h`,
  `IOPCIDevice::configureInterrupts`

### 5.2 Nouveau interrupt model

Nouveau installs the operating-system IRQ before arming top-level GPU interrupt
sources. Its handler unarms top-level sources, re-arms MSI as required, reads
pending masks, dispatches bounded handlers, masks unhandled status, and then
re-arms top-level sources.

Reference:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/core/intr.c`,
  `nvkm_intr_install`
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/core/intr.c`, `nvkm_intr`
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/core/intr.c`,
  `nvkm_intr_unarm`
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/core/intr.c`,
  `nvkm_intr_rearm`

This is an ordering reference, not permission to copy generation-specific
mask, status, acknowledgement, or re-arm registers without further evidence.

### 5.3 IOKit DMA mapping

`IODMACommand` translates an `IOMemoryDescriptor` into device-visible I/O bus
addresses. `prepare()` may allocate mapping resources and may block. It must be
paired with `complete()`. `gen64IOVMSegments()` emits the segments constrained
by the command specification.

References:

- `xnu/iokit/IOKit/IODMACommand.h`, `withSpecification`
- `xnu/iokit/IOKit/IODMACommand.h`, `setMemoryDescriptor`
- `xnu/iokit/IOKit/IODMACommand.h`, `prepare`
- `xnu/iokit/IOKit/IODMACommand.h`, `synchronize`
- `xnu/iokit/IOKit/IODMACommand.h`, `complete`
- `xnu/iokit/IOKit/IODMACommand.h`, `gen64IOVMSegments`

The API documentation states that preparation may block and must not occur in
interrupt context, while holding a spin lock, or inside a gated action that
cannot block safely.

### 5.4 Address width and coherency

Nouveau reports a 47-bit DMA address capability for the Turing MMU path and
falls back to 32 bits if the platform DMA setup cannot satisfy the requested
width.

References:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/mmu/tu102.c`,
  Turing MMU function table
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/engine/device/pci.c`,
  `nvkm_device_pci_new`

Nouveau also does not assume ARM platforms are CPU coherent in its PCI device
function table.

Reference:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/engine/device/pci.c`,
  `nvkm_device_pci_func`

These facts establish that address width and coherency require validation. They
do not establish that Apple Silicon accepts a 47-bit mapping or that all GPU
buffers are non-coherent.

## 6. Evidence Required Before C2 and Future Gate G

Before C2, the masked-state verification must be source-confirmed for the target
Turing chipset. The remaining trigger and acknowledgement details are blockers
for future Gate G hardware interrupt handling:

- Exact Turing top-level interrupt controller implementation selected for the
  target chipset.
- Exact registers and masks that leave all GPU interrupt sources disabled.
- Exact pending, acknowledgement, block, allow, and re-arm behavior.
- A safe method to produce one expected interrupt without initializing FIFO,
  display, or a destructive engine path.
- Exact test behavior when MSI is delivered with no GPU pending bit.
- Exact Turing hardware path used for the first DMA operation.
- The path's register or command format.
- Required source and destination address domains.
- Required alignment and length limits.
- Completion and timeout conditions.
- Stop, abort, and reset behavior after timeout.
- Cache synchronization direction for the chosen buffer and operation.
- Whether the selected path can be safely used before GSP, FIFO, or full GPU
  initialization.

Until the interrupt items are source-confirmed, interrupt implementation stops
at C1. Gate D remains host-side regardless: an IOMMU mapping may be created and
inspected with Bus Master disabled.

## 7. Proposed Interrupt Components

The interrupt implementation adds only these components:

```text
kext/
  platform/
    InterruptController.h
    InterruptController.cpp
  device/
    InterruptState.h
    InterruptSnapshot.h
  diagnostics/
    InterruptRing.h

tools/
  gpu-interrupt-probe/

tests/
  host/
    InterruptStateTests.cpp
    InterruptRingTests.cpp
  mock/
    InterruptLifecycleTests.cpp
```

No engine-specific interrupt handler is added in Gate C. Engine and FIFO
handlers belong to the later plan that generates GPU work.

### 7.1 `InterruptController`

`InterruptController` owns the operating-system interrupt resources for one PCI
function.

Responsibilities:

- Request the selected PCI interrupt type and vector count.
- Create the `IOInterruptEventSource` in a disabled state.
- Attach the event source to the existing device work loop.
- Enable and disable OS delivery.
- Maintain a bounded interrupt-delivery count.
- Route serialized handling to a device-owned action.
- Prevent callbacks after shutdown begins.
- Remove the event source from the work loop before release.
- Record whether interrupt configuration changed provider state.

It must not:

- Read or write generation-specific GPU interrupt registers.
- Interpret engine status.
- Allocate memory in an interrupt action.
- Call `IODMACommand::prepare()` or `complete()`.
- Call a blocking user-notification path.
- Access BAR0 after the MMIO region is detached.

### 7.2 `InterruptState`

Interrupt lifetime uses a typed state:

```text
Unavailable
  -> Configured
  -> EventSourceCreated
  -> EventSourceAttached
  -> DeliveryEnabled
  -> DeliveryDisabled
  -> Drained
  -> Released
```

GPU interrupt arming is deliberately a different state owned by the future
generation-specific interrupt block:

```text
GpuSourcesUnknown
  -> GpuSourcesMasked
  -> GpuTestSourceArmed
  -> GpuSourcesMasked
```

The operating-system event source must never be described as proof that GPU
sources are masked or armed.

### 7.3 `InterruptSnapshot`

The immutable diagnostic snapshot records:

- Requested and allocated interrupt type.
- Requested and allocated vector count.
- Selected source index.
- Current OS-delivery state.
- Current GPU-source state.
- Total callbacks observed.
- Expected callbacks observed.
- Spurious callbacks observed.
- Callbacks suppressed during shutdown.
- Storm-protection activation count.
- First and last interrupt event IDs.

It contains no raw status register values in the normal ABI. Development builds
may retain a bounded internal status record after the generation-specific
controller is implemented.

### 7.4 `InterruptRing`

`InterruptRing` is a fixed-capacity kernel buffer for recent interrupt metadata.

Rules:

- Allocate it before enabling interrupt delivery.
- Never allocate or resize it from an interrupt action.
- Use fixed-width records.
- Store event ID, sequence, timestamp, state, and sanitized source category.
- Do not store kernel pointers, physical addresses, IOVA values, or arbitrary
  register dumps.
- On overflow, overwrite or suppress according to one documented policy and
  increment a lost-record count.
- Freeze the ring when the device enters a fatal or device-lost state.

The first C0/C1 version may record only callback arrival and lifecycle events.

## 8. Interrupt Context Model

`IOInterruptEventSource` delivers its configured action through the work loop.
The driver must still design for a bounded hardware handling path because later
generation-specific logic may execute close to primary interrupt context or may
need to mask hardware immediately.

The design separates two roles:

### 8.1 Bounded interrupt action

Allowed work:

- Check the lifecycle generation and stopping flag.
- Increment bounded counters.
- In a later gate, perform source-confirmed top-level mask, pending,
  acknowledgement, and re-arm operations once those operations exist.
- Record a fixed-size event.
- Signal already allocated deferred work.

Forbidden work:

- Memory allocation.
- Firmware loading.
- DMA mapping preparation or completion.
- User-memory access.
- Waiting for a command gate held by the interrupted path.
- Waiting for GPU completion.
- Unbounded register polling.
- Large or repeated kernel logging.
- Resetting the GPU or PCI function.

### 8.2 Deferred work-loop action

Allowed work:

- Decode copied status from a bounded record.
- Replace the immutable diagnostic snapshot.
- Notify a diagnostic waiter through a pre-established mechanism.
- Apply rate limiting and storm policy.
- Transition the device to a faulted state.

The deferred path must not re-read status registers after shutdown has detached
BAR0. Every deferred item carries a lifecycle generation and is discarded if it
belongs to an old device instance.

## 9. C0: Configure Without Delivery

C0 proves that interrupt objects can be acquired and released while no callback
can occur through the project event source.

### 9.1 Acquisition Sequence

1. Confirm Gate B reached `IdentityKnown` for an approved Turing GPU.
2. Confirm Bus Master is disabled.
3. Confirm no generation-specific code has armed GPU interrupt sources.
4. Query provider interrupt capabilities through the target KDK.
5. Request exactly one interrupt vector.
6. Prefer MSI when source-confirmed as available; otherwise fail the MSI test
   rather than silently changing the test goal.
7. Create `IOInterruptEventSource` disabled.
8. Add it to the existing device work loop.
9. Allocate and initialize `InterruptRing` before delivery is possible.
10. Publish a C0 diagnostic snapshot.

Postconditions:

- Interrupt state is `EventSourceAttached`.
- OS delivery remains disabled.
- GPU-source state remains `GpuSourcesUnknown` or a separately proven
  `GpuSourcesMasked`.
- No callback count has increased through this event source.

### 9.2 C0 Failure Behavior

Failure unwinds:

1. Keep event source disabled.
2. Remove it from the work loop if attached.
3. Release the event source.
4. Release interrupt diagnostic storage.
5. Release or return provider interrupt configuration according to the public
   KDK lifecycle contract.
6. Leave Bus Master disabled.
7. Continue the Gate B shutdown order.

The target KDK must be checked for whether interrupt configuration has an
explicit deconfiguration API or is released with provider lifecycle. The code
must not invent one.

## 10. C1: Enable OS Delivery with GPU Sources Masked

C1 proves OS interrupt delivery can be enabled without intentionally generating
a GPU interrupt.

### 10.1 Entry Conditions

- C0 passes host, mock, and hardware lifecycle tests.
- A generation-specific source review identifies how to verify GPU top-level
  sources are masked without acknowledging or clearing unrelated state.
- The verification is read-only, or any required write is separately approved
  with exact source and lifecycle precondition.
- BAR0 is still mapped and stable.
- Bus Master remains disabled.

If the GPU-source mask state cannot be proven, remain at C0.

### 10.2 Enable Sequence

1. Serialize lifecycle state.
2. Clear project counters and initialize the ring sequence.
3. Verify shutdown has not begun.
4. Verify the approved GPU-source masked state.
5. Set GPU-source state to `GpuSourcesMasked`.
6. Enable the `IOInterruptEventSource`.
7. Set OS interrupt state to `DeliveryEnabled`.
8. Observe for one bounded quiet interval.
9. Disable the event source.
10. Set interrupt state to `DeliveryDisabled`.
11. Drain already queued callbacks.
12. Set interrupt state to `Drained`.

The quiet interval is a named test duration justified as an observation window,
not a hardware-completion timeout.

### 10.3 Unexpected Callback in C1

Any callback is unexpected because no project test source was armed.

The bounded action must:

1. Record one spurious-callback event.
2. Increment the callback and spurious counters.
3. Prevent repeated log output.
4. Keep or restore the source-confirmed GPU masked state when safe.
5. Request immediate deferred disable of OS delivery.

The deferred path must:

1. Disable the event source.
2. Mark C1 failed.
3. Freeze the relevant diagnostic snapshot.
4. Require manual analysis before C2.

It must not guess which GPU engine produced the interrupt.

## 11. Drain Semantics

An event source is drained when:

- New OS delivery is disabled.
- The callback entry counter is stable across the bounded drain check.
- All queued deferred interrupt records for the current lifecycle generation
  have been consumed or cancelled.
- No callback can access BAR0 after the drain point.

The implementation maintains:

- `callbacksEntered`.
- `callbacksExited`.
- `deferredQueued`.
- `deferredCompleted`.

Drain succeeds only when entered equals exited and queued equals completed for
the captured lifecycle generation.

Do not implement drain as an unbounded sleep. Use a named timeout, report the
counts on failure, and transition the device offline if drain cannot be proven.

## 12. Storm Protection Framework

Storm protection exists before C2 even though no expected source is armed.

Policy:

- Count callbacks in fixed time windows without allocating memory.
- On the first unexpected callback, request deferred delivery disable.
- Suppress repeated identical logs.
- If callbacks continue after disable is requested, record one fatal storm
  event and mark the device offline.
- Never repeatedly enable delivery to see whether the storm returns.
- Never release BAR0 until OS delivery is disabled and callbacks are drained.
- Never release an interrupt ring while a callback can write it.

Threshold values are named diagnostic constants. They are not selected until
the target KDK callback semantics are measured or documented.

## 13. Interrupt Teardown Order

Gate C extends the unified shutdown order from document 01:

1. Block new clients and new interrupt tests.
2. Mark interrupt shutdown requested.
3. Mask GPU sources using only the approved generation-specific operation.
4. Disable the OS event source.
5. Drain callbacks and deferred records.
6. Remove the event source from the work loop.
7. Release the event source.
8. Release the interrupt ring and immutable interrupt snapshot.
9. Continue with BAR0 unmap and Gate B cleanup.

If GPU-source masking fails, do not release BAR0 merely to continue cleanup.
First disable OS delivery and record that hardware interrupt state is unknown.
Because Bus Master is disabled in C0/C1, the system risk is bounded compared to
later phases, but the driver must not claim a clean hardware shutdown.

## 14. Proposed DMA Components

The D0-D3 implementation adds only kernel-owned buffer and mapping support:

```text
kext/
  platform/
    DmaBuffer.h
    DmaBuffer.cpp
    DmaMapping.h
    DmaMapping.cpp
  device/
    DmaState.h
    DmaSnapshot.h

tools/
  gpu-dma-map-test/

tests/
  host/
    DmaSegmentValidationTests.cpp
    DmaStateTests.cpp
  mock/
    DmaMappingLifecycleTests.cpp
```

These classes do not know about GPU page tables, VRAM, channels, or engines.

### 14.1 `DmaBuffer`

`DmaBuffer` owns one kernel memory descriptor suitable for a bounded test
transfer.

Responsibilities:

- Allocate the requested test length with an explicit I/O direction.
- Zero-initialize memory before it can be made device-visible.
- Provide checked CPU reads and writes within the buffer length.
- Keep the memory descriptor alive while any `DmaMapping` references it.
- Release the descriptor only after all mappings are complete.

It must not:

- Return a CPU physical address.
- Assume physical contiguity.
- Map user task memory.
- Allocate from interrupt context or under a spin lock.
- Be resized after a mapping is prepared.

### 14.2 `DmaMapping`

`DmaMapping` owns one `IODMACommand` and its association with one `DmaBuffer`.

Responsibilities:

- Create the command with explicit address, segment, transfer, and alignment
  constraints.
- Assign the memory descriptor without accidental auto-prepare.
- Call `prepare()` from an allowed blocking context.
- Generate and validate every IOVA segment.
- Perform explicit cache or bounce-buffer synchronization when required.
- Pair every successful `prepare()` with exactly one `complete()`.
- Clear the descriptor only after completion.
- Preserve the first mapping or cleanup error.

It must not expose generated IOVA values to user space or normal logs.

### 14.3 `DmaSnapshot`

The sanitized snapshot records:

- Requested and effective address width.
- Requested buffer length.
- Effective prepared length.
- Segment count.
- Minimum and maximum segment length.
- Required alignment.
- I/O direction.
- Mapping and synchronization state.
- Whether a 32-bit constrained retry was used.
- Bus Master state before, during, and after the test.
- Stable event IDs and validation flags.

It does not contain segment addresses.

## 15. DMA State Model

DMA object lifetime uses explicit states:

```text
Empty
  -> BufferAllocated
  -> CommandCreated
  -> DescriptorAssigned
  -> MappingPrepared
  -> SegmentsGenerated
  -> SegmentsValidated
  -> CpuSynchronizedForDevice
  -> DeviceUsePermitted
  -> DeviceUseFinished
  -> CpuSynchronizedForHost
  -> MappingCompleted
  -> DescriptorCleared
  -> Released
```

D0-D3 stop at `SegmentsValidated`, then transition directly through
`MappingCompleted`, `DescriptorCleared`, and `Released`. The `DeviceUse*`
states are unreachable until the Gate G copy-engine plan is approved.

Rules:

- `MappingPrepared` means an Apple IOMMU mapping exists, not that the GPU has a
  valid GPU virtual address.
- `SegmentsValidated` means the IOVA list satisfies host-side constraints, not
  that a GPU engine can consume the list directly.
- Only the future Gate G copy-engine phase may enter `DeviceUsePermitted`.
- `complete()` is illegal before successful `prepare()` and mandatory after it.
- A failed `complete()` leaves the mapping in an error state; it is not silently
  treated as released.

## 16. Initial DMA Constraints

The first mapping is deliberately small and conservative.

Required policy:

- Kernel-owned buffer only.
- One allocation per test instance.
- One `IODMACommand` per active mapping.
- Fixed compile-time maximum test length.
- Page-aligned allocation and prepared range.
- Explicit maximum segment count.
- Explicit maximum segment size.
- No transfer crosses the prepared range.
- No scatter/gather array is allocated on the stack.

The exact buffer length, maximum segment size, alignment, and maximum segment
count must be named constants selected in the implementation plan for the chosen
DMA mechanism. D0-D3 may use stricter host-side values than future engines.

No value is selected merely because it is common in another driver.

## 17. Address-Width Policy

Turing Nouveau reports 47 DMA address bits. The first mapping attempts a
47-bit `IODMACommand` specification when the selected KDK accepts that width.

Rules:

- Request 47 bits explicitly for the primary test.
- Validate every emitted segment end address fits within 47 bits.
- If command creation or preparation cannot satisfy 47 bits, fail that test and
  record the exact IOKit error.
- A 32-bit attempt is a separate, explicitly requested compatibility test.
- Do not silently mutate the active mapping from 47 to 32 bits.
- Record `effectiveAddressBits` in the snapshot.
- Do not assume a 47-bit Apple IOVA can be inserted into a GPU PTE until the GPU
  MMU plan verifies the address domain and PTE encoding.

The 32-bit compatibility test may proceed only if:

- The target KDK can constrain generated IOVAs to 32 bits.
- The complete prepared range fits under the constraint.
- The future selected device path supports that address width.
- The test result is reported as 32-bit constrained, not general DMA support.

## 18. D0: Allocate a Wired Kernel Buffer

D0 validates CPU-side buffer lifecycle with Bus Master disabled.

### 18.1 Allocation Sequence

1. Confirm Gate C teardown is complete or interrupt delivery is disabled and
   drained.
2. Confirm Bus Master is disabled by reading PCI configuration space.
3. Validate requested length against the phase maximum.
4. Allocate a kernel-owned memory descriptor using target-KDK public APIs.
5. Confirm returned length is at least the requested length.
6. Zero the complete test range.
7. Write a deterministic test pattern through checked CPU accessors.
8. Read back and verify the pattern before any DMA mapping exists.
9. Publish a D0 snapshot without addresses.

### 18.2 Allocation Options

Do not require physical contiguity unless the selected Gate G copy mechanism
has a source-confirmed need for it. `IODMACommand` exists to map a descriptor
into device-visible segments; forcing contiguous physical memory is not a
substitute for IOMMU mapping.

Cache policy and direction are explicit. The implementation must document why
the selected options are suitable for:

- CPU writes before possible device reads.
- Possible device writes before CPU reads.
- The target Apple Silicon coherency model.

Until coherency is hardware-confirmed, use synchronization calls rather than
assuming coherent visibility.

### 18.3 D0 Failure Cleanup

On failure:

- No `IODMACommand` exists.
- Zero sensitive test data when practical.
- Release the descriptor.
- Leave Bus Master disabled.
- Preserve the allocation error and state.

## 19. D1: Prepare the Apple IOMMU Mapping

D1 creates an IOMMU mapping without permitting device access.

### 19.1 Command Specification

Create `IODMACommand` with:

- A 64-bit host-endian output segment function.
- Explicit address width.
- Explicit maximum segment size.
- `kMapped` behavior, not bypassed physical addressing.
- Explicit maximum transfer size.
- Explicit alignment.
- The mapper associated with the provider when required by the target KDK.

Do not use `kBypassed`. The project requires an Apple IOMMU mapping and does not
program CPU physical addresses into the GPU.

### 19.2 Preparation Context

`setMemoryDescriptor()` and `prepare()` may block. They must run:

- On a client or dedicated worker context allowed to block.
- Outside interrupt handling.
- Outside spin locks.
- Outside a command-gate action if the target KDK documents that preparation
  cannot safely block there.

Lifecycle serialization must reserve the mapping operation before leaving the
gate, then validate the reservation generation after blocking work completes.
If shutdown began meanwhile, complete and release the new mapping without
publishing it.

### 19.3 Preparation Sequence

1. Reserve a mapping operation and retain the buffer.
2. Create the `IODMACommand` with the selected specification.
3. Assign the memory descriptor with auto-prepare disabled.
4. Reconfirm Bus Master is disabled.
5. Call `prepare()` for the exact offset and length.
6. Record successful prepared offset and length.
7. Re-enter lifecycle serialization.
8. Reject publication if lifecycle generation changed.
9. Set state to `MappingPrepared`.

No BAR0 access or GPU programming occurs in this sequence.

### 19.4 Preparation Failure

If `prepare()` fails:

- Do not call `complete()` unless the target KDK reports partial preparation
  requiring it.
- Clear the memory descriptor according to the API contract.
- Release the command.
- Release the retained buffer.
- Leave Bus Master disabled.
- Record whether the primary 47-bit or separate 32-bit test failed.

The exact behavior after partial `setMemoryDescriptor()` or `prepare()` failure
must be mock-tested against the wrapper contract.

## 20. D2: Generate and Validate IOVA Segments

D2 inspects the prepared mapping while the device cannot initiate DMA.

### 20.1 Segment Generation

Use `gen64IOVMSegments()` with a preallocated, bounded array.

Loop rules:

- Begin at prepared offset zero relative to the prepared range.
- Bound the number of API calls.
- Bound total output segments.
- Require forward progress in the returned offset.
- Stop only when the complete prepared length is represented.
- Treat zero-length segments as invalid.
- Treat repeated or backward offsets as invalid.
- Preserve the exact IOKit error on failure.

### 20.2 Segment Validation

For every segment, validate:

- Address is aligned to the command requirement.
- Length is non-zero.
- Length does not exceed maximum segment size.
- Address plus length does not overflow 64 bits.
- Last byte fits within effective address width.
- Sum of segment lengths does not overflow.
- Cumulative length exactly equals the prepared length.
- Segment count does not exceed the phase maximum.

Do not require segments to be adjacent. Do not merge segments merely to make a
future engine interface simpler.

### 20.3 Address Privacy

Full IOVA values may be held only in the live kernel mapping object.

Normal diagnostics expose:

- Segment count.
- Length statistics.
- Address-width validation result.
- Alignment validation result.

A development-only trace may hash an address with a per-boot key for correlation
if later debugging requires it. Raw IOVA logging is prohibited.

### 20.4 Cache Synchronization Dry Run

D2 may exercise synchronization calls without device access to verify API
lifecycle behavior:

1. Write a deterministic CPU pattern.
2. Call synchronization in the direction required before device read.
3. Do not enable Bus Master or program the GPU.
4. Call synchronization in the direction required before host read.
5. Verify CPU-visible data remains unchanged.

This proves only that the API calls succeed in the tested lifecycle. It does not
prove device/CPU cache coherency.

### 20.5 D2 Handoff to D3

After validation:

1. Confirm Bus Master is still disabled.
2. Publish the sanitized D2 result.
3. Keep the buffer, descriptor, command, and prepared mapping alive.
4. Enter D3 immediately through the serialized diagnostic operation.

The client cannot pause the test between D2 and D3 or receive an IOVA. D3 is the
only subphase that completes and releases the mapping.

## 21. D0-D3 Teardown and Failure Matrix

| Highest reached state | Required cleanup |
| --- | --- |
| `BufferAllocated` | Zero as required, release buffer |
| `CommandCreated` | Release command, release buffer |
| `DescriptorAssigned` | Clear descriptor, release command and buffer |
| `MappingPrepared` | Complete, clear descriptor, release command and buffer |
| `SegmentsGenerated` | Same as prepared; discard segment array |
| `SegmentsValidated` | Same as prepared; preserve sanitized result |
| Synchronization dry run | Complete after final synchronization |

At every row:

- Bus Master must read disabled before CPU-side mapping resources are released.
- Cleanup remains idempotent.
- A `complete()` error is preserved and prevents a clean-release claim.
- No shutdown path waits indefinitely for a device that was never programmed.

## 22. C2: Quiet-Window and Isolation Test

C2 repeats C1 under controlled observation and validates that unexpected OS
callbacks are contained. It does not intentionally trigger the GPU.

### 22.1 Entry Conditions

- C1 passes its single quiet-window test.
- The target Turing masked-state verification has an exact source path and
  reviewed implementation.
- The verification does not depend on FIFO, a channel, or initialized engines.
- Interrupt delivery can be disabled and drained on the target KDK.
- Bus Master is disabled.

If the masked-state operation requires unreviewed acknowledgement writes, C2 is
blocked.

### 22.2 Test Cycle

Each bounded iteration performs:

1. Confirm the service and BAR0 mapping are live.
2. Confirm Bus Master is disabled.
3. Confirm the approved GPU masked state.
4. Reset per-iteration software counters.
5. Enable the OS event source.
6. Observe for the named quiet interval.
7. Disable the OS event source.
8. Drain callbacks and deferred work.
9. Confirm no expected GPU source was armed.
10. Record the iteration result in the immutable snapshot.

Iterations stop at the configured maximum or the first failure. A callback is a
failure signal, not proof that the interrupt stack works end to end.

### 22.3 Isolation on Unexpected Callback

On the first unexpected callback:

- The bounded action records arrival and requests delivery disable.
- No engine-specific register is read or acknowledged.
- Deferred work disables delivery and marks the iteration failed.
- The current interrupt ring is frozen.
- The driver verifies Bus Master remains disabled.
- Gate B resources remain attached until delivery is drained.

If callbacks continue after the OS event source is disabled, mark the device
offline and require a full power cycle before another C2 attempt.

## 23. C3: Repeated Disable, Drain, and Storm Protection

C3 validates lifecycle robustness rather than GPU functionality.

Required scenarios:

- Repeated enable, quiet wait, disable, and drain.
- Shutdown initiated while the quiet interval is active.
- Provider termination immediately before enable.
- Provider termination immediately after disable.
- Diagnostic client exit during the quiet interval.
- Injected software notification into deferred processing without a hardware
  interrupt.
- Mock callback arrival before and after shutdown generation changes.
- Counter saturation and ring overflow behavior.

The software notification test exercises the deferred pipeline only. It must be
reported as injected software work, not a PCI or GPU interrupt.

C3 passes only when:

- Every cycle ends with delivery disabled and drained.
- No callback accesses BAR0 after drain.
- Ring and snapshot release never race callback writes.
- Repeated shutdown is idempotent.
- Storm policy disables delivery on the first unexpected callback.
- No test automatically re-enables delivery after a storm.

## 24. D3: Complete and Release the Mapping

D3 is the final Gate D subphase and does not allow device access.

### 24.1 Completion Sequence

1. Confirm the mapping reached `SegmentsValidated`.
2. Confirm no GPU object contains any emitted IOVA.
3. Confirm Bus Master is disabled through config-space read-back.
4. Perform the final host-side synchronization required by the selected
   direction.
5. Call `complete()` exactly once.
6. Clear the memory descriptor without implicit second completion.
7. Release the `IODMACommand`.
8. Zero the bounded test buffer when required.
9. Release the buffer descriptor.
10. Publish the sanitized final result.

### 24.2 Completion Failure

If `complete()` fails:

- Preserve the mapping object until the wrapper's documented recovery path has
  run.
- Do not report the mapping as released.
- Do not retry `complete()` indefinitely.
- Keep Bus Master disabled.
- Mark the device unavailable for later Gate G work.
- Require a Kext unload or system restart according to the target KDK behavior.

The implementation must not free a descriptor merely because CPU code no longer
needs it if IOKit still considers the DMA command prepared.

## 25. Bus Master Policy for This Phase

Gate C and Gate D never enable Bus Master.

The code added by this document may:

- Read the command bit.
- Disable the bit.
- Verify it remains disabled.
- Record attempted unexpected changes.

It may not:

- Call the target KDK enable operation with `true`.
- Restore the command value captured before project ownership.
- Expose an enable selector to diagnostics.
- Temporarily enable the bit to test whether an interrupt or mapping works.

This restriction should be enforceable in code structure. The Gate C/D platform
interface may expose `disableBusMaster()` and `isBusMasterEnabled()`, but not a
general public setter.

## 26. Gate G Conditions for First Bus Master Enable

The later copy-engine plan may add a narrowly scoped enable operation only when
all of these are implemented and reviewed:

- Gate C and Gate D are hardware-verified.
- GPU initialization has reached a known state.
- The Apple IOMMU mapping is prepared and retained.
- GPU page tables map the exact emitted IOVAs.
- GPU VA map/unmap isolation tests pass with Bus Master still disabled where
  possible.
- FIFO and one Turing GPFIFO channel are initialized.
- USERD, push buffer, GPFIFO, semaphore, and channel instance memory are alive.
- A `TURING_DMA_COPY_A` object is attached to the correct runlist or engine.
- The copy command format and address domains are source-confirmed.
- Interrupt masking and FIFO non-stall acknowledgement are implemented.
- A bounded fence timeout and device-lost transition exist.
- Timeout handling prevents any mapping release while the GPU may continue.
- Teardown disables submissions, stops the channel, drains interrupts, disables
  Bus Master, and only then releases mappings.

Bus Master must be enabled immediately before the controlled submission path is
ready, not during general device startup.

## 27. Gate G Timeout Invariant

This invariant is recorded here because it constrains every DMA mapping created
in Gate D:

> A timeout does not prove the GPU stopped using memory.

Therefore the later plan must choose one of these outcomes after timeout:

- Prove channel or engine stop through a source-confirmed sequence.
- Complete a source-confirmed GPU or function reset and restore a known state.
- Keep every potentially referenced mapping pinned and transition the device to
  lost until power cycle or unload can safely reclaim it.

Returning an error and freeing the mapping is never an allowed timeout path.

## 28. Diagnostic ABI Extensions

Gate C/D extends the read-only diagnostic ABI from document 01. Clients still
cannot request raw PCI, MMIO, interrupt, or IOVA operations.

New read-only result groups are:

- Interrupt capability and lifecycle snapshot.
- Interrupt quiet-window result.
- DMA mapping specification and segment-validation result.
- DMA lifecycle and cleanup result.

Diagnostic operations are high-level and mode-specific:

```text
QUERY_INTERRUPT_CAPABILITY
RUN_INTERRUPT_QUIET_TEST
QUERY_INTERRUPT_RESULT
RUN_DMA_MAPPING_TEST
QUERY_DMA_RESULT
```

Restrictions:

- Only one interrupt or DMA diagnostic operation may run per device.
- A request selects bounded options, not hardware registers or addresses.
- Test lengths, iteration counts, and timeouts are clamped to phase maxima.
- The Kext chooses interrupt source index and DMA command constraints.
- The Kext returns sanitized immutable results only.
- No selector enables Bus Master.
- No selector returns an IOVA.
- No selector persists a prepared mapping after the diagnostic completes.

Every request uses fixed-width fields, `size`, `version`, zeroed reserved fields,
and checked arithmetic. arm64 and Rosetta x86_64 layout tests are required.

## 29. Stable Event IDs

Additional event ranges are reserved:

| Range | Category |
| --- | --- |
| `0x0800-0x08ff` | Interrupt configuration and event-source lifecycle |
| `0x0900-0x09ff` | Quiet-window, drain, and storm containment |
| `0x0a00-0x0aff` | DMA buffer and command lifecycle |
| `0x0b00-0x0bff` | IOMMU preparation and segment validation |
| `0x0c00-0x0cff` | DMA synchronization and completion |

Required named events include:

- Interrupt configuration accepted or rejected.
- Event source created, attached, enabled, disabled, drained, and released.
- GPU masked state verified or unknown.
- Unexpected callback observed.
- Storm containment activated.
- Drain timeout.
- DMA buffer allocated and released.
- DMA command created and released.
- Descriptor assigned and cleared.
- Mapping prepared and completed.
- Segment generation completed or rejected.
- Address-width or alignment validation failed.
- Unexpected Bus Master enabled state observed.
- `complete()` failed.

## 30. Required Host and Mock Tests

### 30.1 Interrupt State Tests

`tests/host/InterruptStateTests.cpp` covers:

- Every legal C0-C3 transition.
- Rejection of enable before event-source attachment.
- Rejection of release before disable and drain.
- Shutdown from every interrupt state.
- Lifecycle-generation invalidation of deferred work.

### 30.2 Interrupt Ring Tests

`tests/host/InterruptRingTests.cpp` covers:

- Fixed-capacity insertion.
- Selected overflow policy.
- Lost-record counting.
- Freeze behavior.
- Counter saturation.
- Concurrent producer/consumer behavior under the chosen synchronization model.

### 30.3 Interrupt Lifecycle Mock Tests

`tests/mock/InterruptLifecycleTests.cpp` injects failure at:

- Provider interrupt configuration.
- Event-source allocation.
- Work-loop attachment.
- Masked-state verification.
- Event-source enable.
- Event-source disable.
- Deferred drain.
- Event-source removal.

It also injects callbacks before enable, during quiet observation, after disable,
and after lifecycle generation changes.

### 30.4 DMA State Tests

`tests/host/DmaStateTests.cpp` covers:

- Legal D0-D3 transitions.
- Rejection of device-use states in Gate D.
- Exactly one completion after successful prepare.
- Descriptor-clear ordering.
- Shutdown from every state.

### 30.5 DMA Segment Validation Tests

`tests/host/DmaSegmentValidationTests.cpp` covers:

- One and multiple valid segments.
- Zero-length segment.
- Address-plus-length overflow.
- Cumulative-length overflow.
- Address-width boundary and crossing.
- Misalignment.
- Too many segments.
- Excessive segment size.
- Incomplete and over-complete coverage.
- Non-progressing segment enumeration.
- Independent 47-bit and 32-bit result labeling.

### 30.6 DMA Mapping Lifecycle Mock Tests

`tests/mock/DmaMappingLifecycleTests.cpp` injects failure at:

- Buffer allocation.
- Command allocation.
- Descriptor assignment.
- `prepare()`.
- Prepared-range query.
- Every segment-generation call.
- Synchronization.
- `complete()`.
- Descriptor clear.

The mock verifies reverse cleanup, no double completion, no IOVA disclosure,
and Bus Master remaining disabled.

## 31. Hardware Tool: `gpu-interrupt-probe`

Purpose:

- Run C0-C3 without generating GPU work.

Required options:

```text
--mode capability|quiet|stress
--iterations <bounded-count>
--quiet-ms <bounded-duration>
--timeout-ms <bounded-timeout>
--json <output-path>
--seed <value>
```

Required output:

- Source, Kext, ABI, OS, and KDK versions.
- PCI identity and selected interrupt type.
- Current GPU masked-state evidence ID.
- Enable, disable, callback, deferred, and drain counters.
- Storm and ring-overflow counts.
- Final delivery and drain state.

Success means no unexpected callback occurred and every cycle drained. It does
not mean the GPU generated or acknowledged an interrupt.

## 32. Hardware Tool: `gpu-dma-map-test`

Purpose:

- Run D0-D3 with Bus Master disabled.

Required options:

```text
--address-bits 47|32
--size <bounded-size>
--direction out|in|bidirectional
--iterations <bounded-count>
--timeout-ms <bounded-timeout>
--json <output-path>
--seed <value>
```

Required output:

- Source, Kext, ABI, OS, and KDK versions.
- Requested and effective address width.
- Buffer and prepared lengths.
- Segment count and length statistics.
- Alignment and full-coverage results.
- Synchronization dry-run result.
- Mapping prepare, complete, and release states.
- Bus Master state before and after each iteration.

It never prints segment addresses. Success means Apple IOMMU mapping lifecycle
and segment validation passed. It does not mean the GPU accessed the buffer.

## 33. Target-Hardware Procedure

Run in this order:

1. Re-run Gate B identity diagnostics after a cold boot.
2. Run C0 capability mode with OS delivery disabled.
3. Power-cycle if C0 leaves interrupt configuration uncertain.
4. Run one C1 quiet interval.
5. Inspect logs and snapshot before running repeated C2/C3 cycles.
6. Complete interrupt teardown and verify BAR0 still works.
7. Run one small 47-bit D0-D3 mapping test.
8. Run the 32-bit constrained test only as a separate labeled experiment.
9. Repeat mapping lifecycle with bounded sizes and directions.
10. Verify Bus Master remained disabled in every result.
11. Preserve JSON, kernel logs, IORegistry snapshot, and build identifiers.
12. Cold-power-cycle after any interrupt storm, drain failure, mapping cleanup
    failure, or unexplained PCI command change.

Do not combine the first interrupt and DMA hardware experiments in one Kext
session unless each has already passed separately.

## 34. Gate C Acceptance Criteria

Gate C passes only when:

- Interrupt host and mock tests pass.
- One interrupt vector is configured and released without leaks.
- The event source begins disabled.
- GPU masked state is source-confirmed and verified on the target chipset.
- Quiet tests observe no callback.
- Delivery disable and drain complete within bounded time.
- Shutdown and provider termination cannot race BAR0 teardown.
- Unexpected callback injection activates containment without re-enable.
- Bus Master remains disabled.
- Results explicitly state that no GPU interrupt was generated.

Gate C does not validate FIFO pending bits, engine handlers, GPU-generated MSI,
or non-stall acknowledgement. Those remain Gate G work.

## 35. Gate D Acceptance Criteria

Gate D passes only when:

- DMA host and mock tests pass.
- One kernel-owned bounded buffer is allocated and zero-initialized.
- One `IODMACommand` uses mapped I/O addresses rather than physical bypass.
- `prepare()` and `complete()` are paired exactly once.
- All IOVA segments pass width, alignment, count, length, overflow, and coverage
  validation.
- The 47-bit result is reported independently from any 32-bit constrained run.
- Synchronization dry-run lifecycle succeeds.
- Raw IOVAs never reach user space or normal logs.
- No mapping persists after the diagnostic.
- Bus Master remains disabled before, during, and after every iteration.
- Results explicitly state that the GPU did not access the buffer.

Gate D may be called compiled, host-tested, mock-tested, or hardware-verified
only with the corresponding evidence. It must never be labeled GPU-DMA-verified.

## 36. Deferred Test Record

If target execution is deferred, record:

```text
Test status: deferred
Command: <exact gpu-interrupt-probe or gpu-dma-map-test command>
Required host: <Mac model and Apple Silicon generation>
Required OS/KDK: <exact versions>
Required enclosure/GPU: <models and PCI IDs>
Kext mode: <interrupt or dma-mapping personality>
Reason deferred: <specific reason>
Expected success: <bounded Gate C or Gate D criteria>
Unverified risks: <masked-state, IOMMU, coherency, cleanup, or KDK assumptions>
```

## 37. Evidence Still Missing

- Target-specific Turing top-level masked-state implementation.
- Actual interrupt type and vector availability through the enclosure.
- Target KDK interrupt deconfiguration behavior.
- Event-source callback and drain timing on Apple Silicon.
- Apple IOMMU support for requested 47-bit mappings on the target topology.
- Actual segment distributions for selected allocation sizes.
- Correct cache and synchronization options for each direction.
- Behavior of `complete()` and descriptor clear after injected failures.
- Whether the selected KDK exposes the provider mapper directly or uses the
  default system mapper for this device.

## 38. Entry Conditions for Later Plans

Firmware/GSP research may continue independently after Gate B, but hardware
execution must preserve Gate C/D interrupt and mapping safety rules.

GPU VM, FIFO, and copy-engine implementation may begin after:

- Gate C and Gate D code exists.
- Gate C and Gate D host and mock tests pass.
- Gate C and Gate D are hardware-verified on the exact target.
- The next plan defines GPU initialization and reset containment.
- The GPU MMU plan proves how Apple IOVAs are encoded in GPU PTEs.
- The FIFO plan defines channel, USERD, GPFIFO, semaphore, and doorbell lifetime.
- The copy plan defines first Bus Master enable and timeout quarantine.

No production memory or submission UserClient selector is added before those
plans and gates are complete.
