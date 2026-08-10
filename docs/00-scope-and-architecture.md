# Apple Silicon macOS NVIDIA Driver

## Part 1: Scope and Architecture

Status: current architecture baseline

This document defines the project boundary and the architecture that all later
implementation plans must follow. It intentionally does not contain register
sequences or implementation code. Those belong in the staged bring-up plans.

## 1. Project Goal

Build a research NVIDIA GPU driver stack for Apple Silicon macOS, initially for
an NVIDIA PCIe GPU connected through a Thunderbolt PCIe enclosure.

The first useful result is a headless compute device with:

- Reliable PCI discovery and device lifetime management.
- Safe BAR0 MMIO access.
- Correct Apple IOMMU DMA mappings.
- Interrupt delivery and fault containment.
- Firmware and GSP initialization where required.
- VRAM and pinned host-memory allocation.
- GPU virtual address spaces.
- Copy-engine command submission.
- Compute-engine command submission.
- Fence and timeline synchronization.
- A versioned user-space API.

Native macOS desktop acceleration is not a first-stage goal. A loaded Kext, a
visible PCI device, or an active display connector does not mean that macOS has
accepted the device as a system GPU.

## 2. Baseline Target

The initial hardware target is a single Turing GPU, preferably TU102, TU104, or
TU106. Turing is selected because Nouveau contains both native NVKM and GSP-RM
paths for this generation. That gives the bring-up effort a register-visible
fallback when GSP initialization is not yet working.

Initial platform assumptions:

- Apple Silicon Mac with a Thunderbolt PCIe enclosure.
- Development machine configured to load a third-party Kext.
- One NVIDIA GPU function is owned exclusively by this driver.
- No GPU hot-unplug while destructive hardware initialization is in progress.
- No display ownership during the initial phases.
- No power-management transition beyond the minimum needed to keep the device
  available for testing.
- No multi-GPU, SLI, MIG, SR-IOV, vGPU, P2P, or peer memory.

Ampere and Ada are later targets. GA100 and Ada must be treated as GSP-first
devices because the inspected Nouveau source does not provide a no-firmware
fallback for those paths.

## 3. Explicit Non-Goals for Initial Bring-Up

The following features must not be added to the first Kext milestone:

- `IOFramebuffer`, WindowServer, or display-engine ownership.
- `IOAcceleratorFamily2` or private IOSurface accelerator integration.
- Metal device registration.
- CUDA Unified Memory or transparent CPU/GPU page migration.
- ATS, PRI, PASID, SVA, or pageable system-memory access.
- Arbitrary user-provided command buffers or MMIO mappings.
- Direct user-space access to BAR0, USERD doorbells, or interrupt controls.
- GPU reset initiated by an unprivileged client.
- Firmware upload by an untrusted process.
- Suspend, hibernate, or surprise-removal support before basic recovery works.

These exclusions are safety boundaries, not only scheduling choices. Each item
requires a separate threat model and recovery design.

## 4. Platform Reality

Apple officially supports eGPU use only on Intel Macs. Apple also states that
aftermarket third-party GPU drivers are not compatible with macOS. Public APIs
provide the primitives needed to control a PCIe device, but do not provide a
public route for registering a new Metal GPU or a modern WindowServer
accelerator.

Therefore this project has three distinct feasibility levels:

| Level | Goal | Expected status |
| --- | --- | --- |
| Device control | PCI, MMIO, DMA, MSI, firmware, reset | Technically plausible |
| Compute service | Copy, compute, Vulkan/OpenCL, CUDA subset | Large but bounded project |
| Native macOS GPU | WindowServer acceleration and Metal | Private ABI research; not a maintainable distribution target |

The driver must never report the third level as achieved based on success at
the first or second level.

## 5. Top-Level Architecture

```text
CUDA application            Vulkan/OpenCL application
       |                              |
ZLUDA-derived libcuda          NVK/Rusticl-derived runtime
       |                              |
       +---------- Compute API -------+
                         |
                 Driver broker/service
                         |
              Versioned IOKit UserClient ABI
                         |
+----------------------------------------------------------+
| NVIDIA GPU Kext                                          |
|                                                          |
|  UserClient and validation                               |
|  Object manager: client, VM, memory, context, timeline   |
|  Scheduler and recovery                                  |
|  FIFO, channel, USERD, GPFIFO, semaphore                 |
|  GPU MMU and page-table management                       |
|  VRAM and pinned host-memory management                  |
|  GSP/firmware and engine initialization                  |
|  PCI, BAR, DMA/IOMMU, interrupt, timer, work loop        |
+----------------------------------------------------------+
                         |
                 Thunderbolt PCIe tunnel
                         |
                    NVIDIA GPU
```

The architecture deliberately supports more than one user-space frontend. The
Kext exposes hardware resources and safe submission primitives, not CUDA,
Vulkan, OpenCL, or Metal objects.

## 6. Kernel and User-Space Boundary

### 6.1 Kext Responsibilities

The Kext owns all operations that can compromise kernel integrity or DMA
isolation:

- PCI configuration and device ownership.
- BAR discovery and kernel-only MMIO mappings.
- Bus Master Enable and Memory Space Enable sequencing.
- Apple IOMMU mappings and DMA address generation.
- Firmware validation, staging, and launch.
- GPU reset, initialization, shutdown, and recovery.
- VRAM allocation and GPU page-table updates.
- Channel, runlist, USERD, GPFIFO, and engine-object creation.
- Interrupt acknowledgement and fault collection.
- Submission validation and lifetime tracking.
- Fence completion and device-lost propagation.
- Per-client isolation and cleanup on process exit.

The Kext does not parse CUDA source, PTX, SPIR-V, or Vulkan command buffers.
It may parse narrowly defined NVIDIA object metadata when required to create a
hardware context, but must not accept unbounded firmware or RM object graphs
from an untrusted client.

### 6.2 Broker Responsibilities

A signed arm64 broker is the preferred owner of the privileged UserClient
connection. It provides:

- Architecture-neutral RPC for native arm64 and Rosetta x86_64 clients.
- Policy, quotas, and per-process accounting.
- Shader/module caching.
- Translation from frontend objects to typed Kext handles.
- Recovery after a client exits without releasing resources.
- A stable compatibility boundary when the Kext ABI changes.

Using a broker avoids requiring every CUDA application to carry a DriverKit or
Kext access entitlement. It also prevents a compatibility library loaded into
an arbitrary process from receiving direct access to privileged driver calls.

### 6.3 Frontend Responsibilities

User-space frontends implement API semantics:

- CUDA context, stream, event, module, function, and error behavior.
- PTX, SPIR-V, NIR, or cubin parsing and compilation.
- Kernel argument layout and launch descriptor construction.
- Vulkan/OpenCL memory and synchronization semantics.
- Optional library compatibility for BLAS, FFT, DNN, and sparse operations.

No frontend may assume that a CUDA pointer is a CPU pointer. GPU virtual
addresses are opaque 64-bit values managed by the driver stack.

## 7. Hardware Core Strategy

The project uses Nouveau and NVIDIA Open GPU Kernel Modules for different
purposes.

### 7.1 Nouveau as the Bring-Up Reference

Nouveau is the primary reference for:

- Chip identification and subsystem construction order.
- Native Turing MMU and FIFO initialization.
- GSP firmware integration.
- VBIOS parsing.
- GP100-and-later PTE/PDE encoding.
- Channel, USERD, GPFIFO, and doorbell behavior.
- Fence and non-stall interrupt behavior.
- Fault decoding.

The Linux DRM, GEM, TTM, scheduler, syncobj, dma-buf, and KMS layers are not
portable and must not be copied as the macOS operating-system model.

### 7.2 NVIDIA Open Modules as the GSP/RM Reference

The NVIDIA open modules are the primary reference for:

- GSP-RM boot and RPC behavior.
- RM client, device, subdevice, memory, GMMU, FIFO, and channel objects.
- Turing-and-later chip HAL behavior.
- The kernel capabilities expected by NVIDIA's CUDA user-space architecture.

The Linux interface under `kernel-open/` must be replaced. The OS-agnostic code
under `src/` is a candidate for selective reuse, but every selected file needs
a dependency and license audit.

### 7.3 Initial Core Decision

For the first Turing bring-up, implement a small native hardware core derived
from Nouveau's MIT-licensed hardware logic. Do not begin by porting the entire
NVIDIA RM object system.

Reasons:

- Smaller trusted kernel surface.
- Easier register-level diagnosis before GSP is operational.
- A typed project-specific UserClient ABI is safer than emulating Linux RM
  ioctls.
- Copy and basic compute do not require full CUDA RM compatibility.

After native Turing copy/compute works, add a GSP-backed hardware provider. At
that point selected NVIDIA RM/GSP components may replace native implementations
behind the same internal interfaces. Ampere/Ada support depends on this phase.

## 8. Internal Kext Layers

The Kext must keep platform code, generic GPU resource management, and
generation-specific hardware code separate.

```text
NvidiaGpuService
  |
  +-- Platform
  |     PciDevice
  |     MmioRegion
  |     DmaMapping
  |     InterruptController
  |     WorkLoop and timers
  |
  +-- Device Core
  |     DeviceStateMachine
  |     ObjectTable
  |     MemoryManager
  |     VirtualMemoryManager
  |     SubmissionManager
  |     TimelineManager
  |     RecoveryManager
  |
  +-- Hardware Provider
        NativeTuringProvider
        GspRmProvider
          |
          +-- chip-specific HAL
```

Rules:

- Platform classes contain no GPU-generation policy.
- Hardware-provider classes contain no IOKit UserClient parsing.
- UserClient methods cannot call MMIO helpers directly.
- Every client-visible object has a generated handle and kernel-owned lifetime.
- Every asynchronous operation holds references to all objects it touches.
- Device removal or fatal fault transitions all clients to `device-lost`.

## 9. UserClient ABI Principles

The ABI is typed, versioned, capability-based, and intentionally smaller than
Linux DRM NVIF or NVIDIA RM ioctl interfaces.

Initial object types:

- Device session.
- Memory object.
- GPU virtual-address space.
- Execution context.
- Timeline.

Initial operation families:

- Query device and capability information.
- Create and destroy objects.
- Allocate VRAM or pinned host memory.
- Map and unmap a memory object in a GPU address space.
- Submit bounded push-buffer ranges to a kernel-owned context.
- Wait for or query a timeline value.
- Read sanitized fault and device-status records.

ABI requirements:

- Every structure starts with `size` and `version`.
- Reserved fields must be zero.
- All lengths and offsets use fixed-width integer types.
- Every multiplication and addition is overflow-checked.
- Handles include a generation so stale handles cannot alias new objects.
- User pointers are never retained without an `IOMemoryDescriptor`.
- Shared queues are optional optimizations, never the only control path.
- Unknown flags and selectors return a deterministic unsupported error.
- Kernel addresses, physical addresses, IOVA values, and raw MMIO offsets are
  never returned to clients.

The detailed ABI is specified in a later document after the base device can
start and stop safely.

## 10. ZLUDA Compatibility Position

ZLUDA is a user-space compatibility frontend, not a GPU driver. The following
parts are suitable for reuse:

- Generated CUDA Driver API declarations and symbol exports.
- CUDA error codes and public ABI types.
- CUDA object-lifetime framework.
- Fatbin and PTX discovery.
- PTX parser and target-neutral normalization passes.
- Module cache design.
- Existing client/server RPC as a conceptual Rosetta-to-arm64 precedent.

The following parts must be replaced:

- HIP device, context, memory, module, stream, and event handles.
- HIP runtime calls.
- AMDGPU LLVM intrinsics and target attributes.
- AMDHSA ELF generation and loading.
- rocBLAS, MIOpen, rocFFT, and rocSPARSE forwarding.
- Windows named-pipe and 32-to-64-bit pointer assumptions.

The preferred CUDA compatibility order is:

1. Implement a small ZLUDA-derived `libcuda.dylib` over the project broker.
2. Accept target-matched cubin for the first kernel-launch tests.
3. Add a PTX compiler path using a new NVIDIA backend, potentially lowering
   through NIR to NAK.
4. Add the CUDA Runtime API registration shim.
5. Add selected library providers only after the Driver API is stable.

CUDA Unified Memory, CUDA IPC, graphs, dynamic parallelism, MPS, MIG, CUPTI,
NVML, and graphics interop remain unsupported until explicitly designed.

## 11. Compute API Strategy

The driver must not depend on CUDA compatibility for validation. A small native
test runtime is required first.

Frontend order:

1. Private diagnostic and submission library.
2. Copy and compute conformance tests.
3. Vulkan compute through an NVK-derived backend.
4. OpenCL through Rusticl or a similarly layered frontend.
5. ZLUDA-derived CUDA Driver API subset.

This order keeps hardware bring-up independent from the complexity of CUDA ABI
compatibility and PTX compilation.

## 12. Display and Metal Boundary

Display support is a separate project layer. Nouveau display registers and
methods may eventually provide physical scanout, but they do not provide the
private macOS acceleration ABI.

The compute Kext must therefore avoid taking ownership of display engines,
connectors, or scanout memory during the initial phases. Display work may begin
only after:

- Compute survives repeated client crashes and GPU faults.
- Hot-unplug recovery is proven.
- The driver can reset or quarantine a failed GPU.
- The private macOS graphics ABI has a separately reviewed design.

There is no public mechanism for registering a third-party `MTLDevice`.
Consequently Metal compatibility cannot be a release criterion for the compute
driver.

## 13. Source Baseline

The design references these source snapshots by pinned commit. The snapshots
were vendored locally under the listed paths until 2026-08-11, when they were
removed from the workspace to keep it self-contained. The commit pins remain
authoritative for provenance and for restoring a snapshot when deep per-file
auditing is required. Every non-trivial reference in this workspace records
the exact file and symbol in the owning plan and in inline source-provenance
comments. License and provenance obligations are recorded in `LICENSE`
(GPL-2.0-only) and `PROVENANCE.md`.

| Source | Recorded path | Commit |
| --- | --- | --- |
| Linux Nouveau | `linux-nouveau` | `b643e495ae92e2aa75a54c557a756e02f049781d` |
| Mesa NVK/NAK | `mesa-nouveau` | `f56d52b26b2937b93a518e3346282e312cfb894f` |
| NVIDIA open modules 610.57.04 | `nvidia-open` | `e4a5faa2567f28c8eabe0ebb6422b6d0abcf37eb` |
| XNU | `xnu` | `f6217f891ac0bb64f3d375211650a4c1ff8ca1ea` |
| IOPCIFamily | `iopcifamily` | `4822b27a36e2de70e231ecf2bf3021384fab6ec2` |
| envytools | `envytools` | `f102b82381f3f11cee113d16374c87091db039d9` |
| ZLUDA | `zluda` | `dcc8b0407591fd5bfad116294c7a39482084711e` |

Important reference paths:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/engine/device/base.c`
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/engine/device/pci.c`
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/`
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/mmu/`
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/engine/fifo/`
- `mesa-nouveau/src/nouveau/vulkan/nvkmd/nvkmd.h`
- `mesa-nouveau/src/nouveau/compiler/nak.h`
- `nvidia-open/src/nvidia/src/kernel/gpu/gsp/`
- `nvidia-open/src/nvidia/src/kernel/gpu/mmu/`
- `nvidia-open/src/nvidia/src/kernel/gpu/fifo/`
- `xnu/iokit/IOKit/IODMACommand.h`
- `xnu/iokit/IOKit/IOInterruptEventSource.h`
- `xnu/iokit/IOKit/IOUserClient.h`
- `zluda/zluda/src/lib.rs`
- `zluda/zluda/src/impl/module.rs`
- `zluda/ptx/src/pass/llvm/emit.rs`

## 14. Architecture Gates

Work may advance only when the previous gate is repeatable.

| Gate | Required result |
| --- | --- |
| A | Kext loads, matches, and unloads without enabling DMA |
| B | BAR0 identity reads are stable and bounded |
| C | One PCI interrupt source can be configured, enabled with GPU sources masked, disabled, and drained without a storm |
| D | One kernel-owned Apple IOMMU mapping passes lifecycle and segment validation with Bus Master disabled |
| E | Firmware/GSP path reaches a queryable ready state, if selected |
| F | VRAM and GPU VA map/unmap pass isolation tests |
| G | Copy engine completes a fenced transfer |
| H | Compute engine executes a fixed known kernel |
| I | Typed UserClient survives malformed input and client termination |
| J | Native compute runtime passes stress and fault-injection tests |
| K | Vulkan/OpenCL or CUDA compatibility work may begin |

Device execution against an IOMMU mapping is verified at Gate G because the
reviewed Turing copy path requires GPU VM, FIFO, a GPFIFO channel, and a copy
engine object. Gate D does not enable Bus Master or claim GPU DMA execution.
End-to-end GPU interrupt acknowledgement is also verified at Gate G because the
reviewed controllable Turing non-stall interrupt is emitted through a GPFIFO
channel and handled by the FIFO interrupt path.
