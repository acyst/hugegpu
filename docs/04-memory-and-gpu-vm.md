# Memory Management and GPU Virtual Memory

## Part 5: Gate F

Status: implementation plan in progress; native visibility and invalidation documented

Gate F is:

> Kernel-owned VRAM and pinned-host-memory objects can be allocated, mapped into
> an isolated GPU virtual-address space, unmapped, and destroyed with validated
> page-table and lifetime behavior.

Gate F does not submit copy or compute commands. It prepares the memory and GPU
MMU foundation required by Gate G.

## 1. Preconditions

Implementation may begin when:

- Gate A through Gate D code exists with host and mock tests.
- The selected provider mode is fixed for the test session.
- Native Turing or GSP-RM MMU ownership has a reviewed design.
- Gate E host and mock tests exist when the GSP provider is selected.
- Gate E is hardware-verified, including shutdown, before GSP-backed Gate F
  hardware operations.
- Usable VRAM size and GSP-reserved ranges are known.
- Apple IOMMU mapping lifecycle is hardware-verified.
- Address width and cache synchronization policy are recorded.
- No client submission path exists yet.

## 2. Fixed Safety Boundary

- BAR mappings remain kernel-only.
- Bus Master remains disabled during host-only allocator and page-table tests.
- No GPU command is submitted in Gate F.
- No arbitrary GPU VA is selected by an untrusted client.
- No CPU physical address is used as an IOVA.
- No IOVA is returned to user space.
- No kernel pointer, VRAM offset, or page-table address is returned to user
  space.
- No mapping outlives its memory object or GPU address space.
- No memory object is freed while a page table may reference it.
- No page-table page is freed before TLB invalidation or provider-side unmap is
  complete.
- No sparse, compression, peer, pageable, managed, or userptr memory is exposed.
- No intentional unmapped GPU access is used as an early negative test.
- Unknown MMU faults transition the provider to an offline or quarantined state.

## 3. Address Domains

Gate F keeps each address domain in a distinct type.

| Domain | Meaning |
| --- | --- |
| CPU virtual address | Kext or process mapping used by CPU code |
| CPU physical address | Host physical memory location; never programmed directly |
| Apple IOVA | PCIe-visible address emitted by `IODMACommand` |
| VRAM offset | Byte offset within NVIDIA framebuffer memory |
| GPU virtual address | Address consumed by GPU engines through NVIDIA GMMU |
| Page-table address | Address of NVIDIA GPU page-table storage |
| BAR offset | Offset within a mapped PCI BAR |

Required wrapper names include:

- `CpuVirtualAddress`
- `AppleIova`
- `VramOffsetBytes`
- `GpuVirtualAddress`
- `GpuPageTableAddress`
- `BarOffset`

Conversions require named functions with one documented source and target
domain. Generic integer casts between address wrappers are prohibited.

## 4. Memory Object Types

Gate F supports only two general memory-object types.

### 4.1 VRAM object

Backed by a reserved VRAM range.

Properties:

- Kernel-owned handle.
- Size and alignment in bytes.
- VRAM offset hidden from clients.
- No CPU mapping in the first implementation unless BAR access is separately
  designed.
- Optional zero-on-allocation policy implemented only through a proven path.
- Cannot overlap GSP WPR2, non-WPR heap, VBIOS workspace, or other reserved
  regions.

### 4.2 Pinned host-memory object

Backed by a kernel memory descriptor and prepared `IODMACommand`.

Properties:

- Kernel-owned allocation only.
- Fixed size after creation.
- Live Apple IOVA segments.
- Explicit direction and synchronization state.
- CPU mapping controlled by a later typed UserClient ABI.
- Mapping remains prepared for every interval in which a GPU page table can
  reference it.

User-provided memory, pageable memory, and host registration are later features.

## 5. Internal Components

```text
MemoryManager
  +-- VramAllocator
  +-- HostMemoryAllocator
  +-- MemoryObjectTable

GpuVmManager
  +-- GpuAddressSpace
  +-- GpuVaAllocator
  +-- PageTableAllocator
  +-- PageTableEncoder
  +-- TlbInvalidator
  +-- MappingTable

MmuProvider
  +-- NativeTuringMmuProvider
  +-- GspRmMmuProvider
```

### 5.1 `MemoryManager`

Responsibilities:

- Create and destroy memory objects.
- Enforce global and per-client quotas.
- Keep reserved ranges unavailable to general allocation.
- Track object ownership and reference counts.
- Prevent destruction while mappings or asynchronous operations exist.
- Coordinate cache synchronization for host memory.

### 5.2 `GpuVmManager`

Responsibilities:

- Create isolated GPU address spaces.
- Allocate and free GPU VA ranges.
- Create validated mappings between one memory object and one VA range.
- Allocate and retain page-table storage.
- Encode or request page-table updates through the selected provider.
- Invalidate TLBs through the selected provider.
- Remove mappings before releasing memory or page tables.
- Preserve deterministic cleanup after partial failure.

### 5.3 `MmuProvider`

Responsibilities:

- Hide native-register and GSP-RM implementation differences.
- Report supported page sizes, VA width, DMA width, PTE kinds, and sparse or
  compression capabilities.
- Create and destroy provider-specific address-space state.
- Apply map and unmap batches.
- Perform or request TLB invalidation.
- Report sanitized MMU faults.

It does not parse UserClient requests.

## 6. Provider Separation

Native and GSP-backed MMU operation cannot be mixed in one address space.

Rules:

- Provider mode is selected before `GpuAddressSpace` creation.
- A provider-specific address space cannot migrate in place.
- Page-table objects contain one provider-generation tag.
- A mapping created by one provider cannot be destroyed by another.
- Provider fallback after a failed map/unmap requires complete device teardown.
- GSP loss quarantines every GSP-owned address space and referenced memory.

### 6.1 Native Turing provider

Expected responsibilities:

- Allocate GPU page-table memory.
- Encode GP100/Turing PDE and PTE entries.
- Perform Turing TLB invalidation.
- Maintain native MMU object lifetime.

### 6.2 GSP-RM provider

Expected responsibilities:

- Create the RM-side VASPACE/VMM objects needed by the selected interface.
- Request map and unmap through reviewed typed internal RPC wrappers.
- Retain all RM and memory objects until GSP confirms destruction.
- Reject general RM passthrough from clients.

Exact RM object classes and calls are defined only after the selected r570 MMU
path is audited.

## 7. Gate F State Machines

### 7.1 Memory object

```text
Allocated
  -> BackingReady
  -> CpuInitialized
  -> DeviceVisible
  -> Mappable
  -> DestroyPending
  -> BackingReleased
```

### 7.2 GPU address space

```text
Created
  -> ProviderReady
  -> Empty
  -> MappingsInstalled
  -> BindingEligible
  -> DestroyPending
  -> ProviderDestroyed
```

### 7.3 Mapping

```text
Reserved
  -> Validated
  -> PageTablesAllocated
  -> EntriesPrepared
  -> EntriesVisible
  -> TlbInvalidated
  -> InstalledInactive
  -> UnmapPending
  -> EntriesRemoved
  -> UnmapTlbInvalidated
  -> Released
```

A mapping becomes `InstalledInactive` only after page-table visibility and TLB
invalidation complete. Gate F creates no channel instance block and therefore
does not transition an address space or mapping to engine-active state. A memory
object cannot enter `BackingReleased` while any mapping is not `Released`.

## 8. Initial Feature Set

The first implementation supports:

- One device.
- One provider mode per boot session.
- One kernel diagnostic client.
- One GPU address space at a time.
- 4 KiB GPU pages if source and host-mapping validation permit them.
- Non-compressed mappings.
- Read-write mappings only if the selected source format is confirmed.
- Explicit map and unmap.
- Fixed kernel-selected GPU VA ranges.

Deferred features:

- User-selected GPU VA.
- Capture/replay addresses.
- Sparse mappings.
- Read-only PTEs.
- Compression and comptags.
- Multiple page sizes.
- Eviction and migration.
- Shared or imported memory.
- Peer memory.
- Managed or pageable memory.
- Per-process SVA.

## 9. Evidence Required

Before implementation, confirm:

- Turing GPU VA width and address-space layout.
- Native page-table level structure and entry counts.
- Exact PDE and PTE bit layout.
- Aperture encoding for VRAM versus host IOVA.
- 4 KiB and larger page-size behavior.
- Volatile, privilege, read-only, sparse, and kind fields.
- Page-table memory placement and addressing requirements.
- Turing TLB invalidation registers, masks, barriers, and completion condition.
- Whether Bus Master must be enabled for page-table invalidation.
- Native address-space root binding requirements.
- r570 GSP VMM object and map/unmap interface.
- MMU fault source, acknowledgement, and quarantine behavior.
- Apple 16 KiB host page to 4 KiB GPU-page mapping strategy.

Each item remains a blocker until a later section marks it source-confirmed and
identifies any remaining platform or hardware validation. No entry format or
flush sequence is inferred from general GPU knowledge.

## 10. Evidence Classification for the Native Format

This section records only facts established by the pinned Nouveau source
snapshot. It does not claim that the same operations have run on the target
Mac.

### 10.1 Source-confirmed

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/mmu/tu102.c`,
  `tu102_mmu`, reports a 47-bit device DMA address width.
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/mmu/vmmtu102.c`,
  `tu102_vmm`, selects the GP100 4 KiB and 64 KiB descriptor families and the
  Turing flush function.
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/mmu/vmmgp100.c`,
  `gp100_vmm_desc_12` and `gp100_vmm_desc_16`, define the page-table geometry.
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/mmu/vmmgp100.c`,
  `gp100_vmm_pde`, defines page-directory pointer aperture and address
  encoding.
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/mmu/vmmgp100.c`,
  `gp100_vmm_valid`, defines the normal GP100/Turing PTE control fields.
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/mmu/vmm.c`,
  `nvkm_vmm_ctor`, derives the GPU VA width from the smallest-page descriptor
  chain.
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/mmu/vmm.c`,
  `nvkm_vmm_unref_pdes` and `nvkm_vmm_unref_ptes`, require invalidation before
  cached page-table storage or DMA mappings are released.

### 10.2 Hardware-confirmed

None. The format has not yet been exercised on the selected Mac, enclosure, or
Turing board.

### 10.3 Unverified

- Whether target Apple IOMMU mappings may be encoded as coherent system memory
  or must use the non-coherent aperture.
- Whether a Turing invalidation can be safely issued with PCI Bus Master
  disabled.
- Whether the native PRAMIN visibility sequence in Sections 34-35 is sufficient
  on the selected target.
- The first safe GPU VA window reserved for Gate F diagnostics.
- Whether the native and GSP-RM providers expose identical usable VA limits.

These unverified items remain implementation blockers even though the bit
formats below are source-confirmed.

## 11. GPU VA Width and Address Decomposition

The native Turing VMM uses a 49-bit GPU virtual-address range for the 4 KiB
descriptor chain.

The derivation is:

```text
4 KiB offset:                    12 bits
SPT index:                        9 bits
dual-PDE index:                   8 bits
middle page-directory index:      9 bits
upper page-directory index:       9 bits
root page-directory index:        2 bits
                                  -------
GPU virtual address:             49 bits
```

This follows `nvkm_vmm_ctor()`, which sums all descriptor `bits` values and the
smallest page shift. For `gp100_vmm_desc_12`, that is:

```text
12 + 9 + 8 + 9 + 9 + 2 = 49
```

The 47-bit value in `tu102_mmu.dma_bits` is not the GPU VA width. It constrains
device-visible DMA addresses such as Apple IOVAs. The implementation must use
different constants and types:

```text
kTuringGpuVaBits = 49
kTuringDeviceDmaBits = 47
```

Rules:

- A GPU VA range must fit entirely below `1ULL << 49`.
- An Apple IOVA used by a Turing PTE must fit entirely below `1ULL << 47`.
- Range-end calculations must reject addition overflow before either limit is
  checked.
- The allocator must not infer a sign-extended or mirrored high VA region.
- Gate F uses a bounded provider-selected subrange, not the entire 49-bit
  address space.
- The exact subrange and guard regions remain unverified until instance and
  channel requirements are audited for Gate G.

## 12. Native Page-Size Capabilities

`tu102_vmm.page` advertises the following source-visible capabilities:

| Shift | Size | Descriptor start | Source flags |
| --- | --- | --- | --- |
| 21 | 2 MiB | `gp100_vmm_desc_16[1]` | Sparse, VRAM, compression |
| 16 | 64 KiB | `gp100_vmm_desc_16[0]` | Sparse, VRAM, compression |
| 12 | 4 KiB | `gp100_vmm_desc_12[0]` | Sparse, VRAM, host |

The entries with shifts 47, 38, and 29 have only the sparse capability flag.
They are structural sparse-allocation levels, not ordinary VRAM or host page
sizes for Gate F.

Initial policy:

- Gate F implements only 4 KiB GPU mappings.
- Both VRAM and pinned host-memory objects use 4 KiB GPU-page granularity.
- Sparse mappings are rejected even though the source format supports them.
- 64 KiB and 2 MiB VRAM mappings are deferred.
- Compression and comptag fields are always disabled.
- A mapping must have 4 KiB-aligned GPU VA, backing offset, and size.
- A host object must provide complete IOVA coverage for every encoded 4 KiB
  page.

Apple's 16 KiB CPU page size does not change the NVIDIA GPU page shift. One
prepared 16 KiB host range may describe four 4 KiB GPU pages only if the
returned Apple IOVA coverage is contiguous across all four subpages. That
condition must be checked from the `IODMACommand` segment result; it must not be
assumed from the CPU allocation shape.

## 13. Four-KiB Page-Table Geometry

For 4 KiB pages, GPU VA bits are consumed from root to leaf as follows:

| Level | GPU VA bits | Entries | Entry bytes | Logical bytes | Alignment |
| --- | --- | ---: | ---: | ---: | ---: |
| Root PGD | 48:47 | 4 | 8 | 32 | 4096 |
| Upper PGD | 46:38 | 512 | 8 | 4096 | 4096 |
| Middle PGD | 37:29 | 512 | 8 | 4096 | 4096 |
| Dual PGD | 28:21 | 256 | 16 | 4096 | 4096 |
| Small-page table | 20:12 | 512 | 8 | 4096 | 4096 |
| Page offset | 11:0 | - | - | - | - |

The table follows the descriptor order in `gp100_vmm_desc_12`:

```text
SPT(9, 8, 0x1000)
PGD(8, 16, 0x1000)
PGD(9, 8, 0x1000)
PGD(9, 8, 0x1000)
PGD(2, 8, 0x1000)
```

Each tuple is `(index bits, bytes per entry, address alignment)`. The logical
byte count is the upstream request size. A macOS allocation may round the
backing size up, but it must separately retain:

- Logical table bytes used by the encoder.
- Allocated backing bytes owned by the platform object.
- Required GPU address alignment.
- CPU mapping size.
- Provider-visible page-table address and aperture.

The encoder must reject an index outside the descriptor's entry count. It must
not rely on the rounded allocation size to make an invalid index safe.

### 13.1 Deferred large-page geometry

The 64 KiB leaf is an `LPT` with 32 eight-byte entries, a 256-byte logical
size, and 256-byte address alignment. Nouveau may suballocate such an LPT from
a 4 KiB parent allocation.

Gate F does not implement that suballocation or the 64 KiB mapping path. This
fact is recorded so that a later implementation does not incorrectly require
every hardware table object to have a 4 KiB logical size.

## 14. Page-Directory Pointer Encoding

`gp100_vmm_pde()` builds one 64-bit page-directory pointer from a typed backing
target and page-table address.

Source-confirmed aperture values are:

| Page-table backing target | Bits 2:1 | Additional field |
| --- | ---: | --- |
| Invalid or absent | 0 | None |
| VRAM | 1 | None |
| Coherent system memory | 2 | `VOL`, bit 3 |
| Non-coherent system memory | 3 | None in this helper |

The address contribution is:

```text
encodedAddress = pageTableAddress >> 4
```

The initial encoder interface is conceptually:

```c
struct GpuPageTablePointer {
    GpuPageTableAddress address;
    GpuMemoryAperture aperture;
};

bool encodePageDirectoryPointer(
    const GpuPageTablePointer &pointer,
    uint64_t *encodedValue);
```

Rules:

- The aperture is selected by the provider, never by a UserClient.
- The address must satisfy the descriptor alignment before encoding.
- Address shifting and field insertion use checked fixed-width arithmetic.
- An absent child is encoded as zero, not as an address with aperture zero.
- CPU physical addresses are never accepted.
- A system-memory page-table address must be a live Apple IOVA.
- A VRAM page-table address must be a validated VRAM-domain address.
- The backing mapping remains live while any parent PDE references it.

### 14.1 Dual PDE

`gp100_vmm_pd0_pde()` writes one 128-bit dual PDE as two 64-bit values:

```text
low 64 bits:  pt[0], the large-page/LPT side
high 64 bits: pt[1], the small-page/SPT side
```

For the initial 4 KiB-only path:

- The low 64-bit value is zero.
- The high 64-bit value points to the 4 KiB small-page table.
- The complete 128-bit value is prepared before it is made visible.
- No transient state may leave a stale low half paired with a new high half.

The exact atomicity and write-order mechanism for a 128-bit PDE depends on the
selected CPU mapping and synchronization API. It remains unverified on macOS.
The software encoder must still produce both halves as one value so mock tests
can reject torn-update sequences.

### 14.2 Upper PDEs

`gp100_vmm_pd1_pde()` writes one 64-bit page-directory pointer for each upper
level. The child pointer is written only after the child table has been
allocated, initialized, and made visible to the device.

On removal, the parent pointer is cleared and the required TLB invalidation
must complete before the child backing is released.

## 15. Four-KiB PTE Encoding

The normal GP100/Turing mapping path builds an eight-byte PTE as:

```text
pte = (backingAddress >> 4) | controlFields
```

For adjacent pages, the encoded address contribution advances by:

```text
4096 >> 4 = 0x100
```

Source-confirmed control fields from `gp100_vmm_valid()` are:

| Field | Bits | Gate F policy |
| --- | --- | --- |
| Valid | 0 | Set only for a complete mapping |
| Aperture | 2:1 | Provider-selected |
| Volatile | 3 | Provider-selected from memory policy |
| Privileged | 5 | Zero |
| Read-only | 6 | Zero for the initial read-write mapping |
| Kind | 63:56 | Zero; no compression or comptag use |

Source-confirmed normal mapping aperture values from `gf100_vmm_aper()` are:

| Backing target | Aperture value |
| --- | ---: |
| VRAM | 0 |
| Coherent system memory | 2 |
| Non-coherent system memory | 3 |

The aperture value is shifted into bits 2:1. A VRAM PTE is valid because bit 0
is set; aperture zero alone does not make a normal PTE invalid.

The normal default Nouveau path sets `VOL` for its coherent host-memory target.
The macOS implementation must not copy that policy until Apple IOMMU coherency
and cache synchronization are established for the selected KDK and hardware.
Until then:

- VRAM PTE encoder tests may proceed with aperture zero.
- Host PTE encoder tests cover coherent and non-coherent expected values.
- Hardware host-memory mapping remains blocked.
- The provider, not the generic encoder, chooses the accepted host aperture and
  `VOL` policy.

### 15.1 Initial VRAM PTE policy

For one ordinary 4 KiB VRAM page, the initial control policy is:

```text
VALID = 1
APERTURE = 0
VOL = 0
PRIV = 0
RO = 0
KIND = 0
COMPTAGLINE = 0
```

The backing address is a validated `VramOffsetBytes`, aligned to 4096 bytes.
The encoder converts it to the page-table address field only through a named
VRAM-specific function.

### 15.2 Initial host PTE policy

A host page uses an `AppleIova`, never a CPU physical address. Before encoding
one PTE, validation requires:

- The IOVA is 4 KiB aligned.
- The entire 4 KiB interval is covered by one live prepared mapping.
- The interval does not cross a gap between `IODMACommand` segments.
- The address and end address fit in 47 bits.
- The memory direction and cache state permit future device access.
- The selected coherent or non-coherent aperture policy is hardware-approved.
- The `IODMACommand` remains prepared until after PTE removal and TLB
  invalidation.

The implementation must split an IOVA segment into 4 KiB PTE inputs with
checked addition. It must not require one IOVA segment per GPU page.

## 16. Kind and Compression Policy

`tu102_mmu_kind()` returns a 16-entry kind table and marks kind `0x07` invalid.
Some input kinds map to different non-compressed kinds. `gp100_vmm_valid()`
treats such a difference as a compression request and requires additional
comptag handling on Turing.

Gate F does not expose that behavior.

Rules:

- Only kind `0x00` is accepted.
- The encoded kind field is zero.
- No comptag allocator exists.
- No `PTE_COMPTAGLINE` value is encoded.
- No client-provided kind is accepted.
- Any non-zero kind fails validation rather than being silently normalized.
- GSP-RM compression support does not change the native Gate F policy.

## 17. Encodings Explicitly Deferred

The source contains encodings that Gate F must recognize during review but must
not expose:

- Sparse PTE: valid clear with `VOL` set.
- Large-page invalid state using the privileged field.
- Read-only mappings.
- Privileged mappings.
- Atomic-disable control used by the PFN path.
- PFN and user-page mapping paths.
- 64 KiB and 2 MiB mappings.
- Compressed kinds and comptag lines.
- Peer-memory aperture.
- Fault replay and targeted fault cancellation.

The encoder API uses a closed internal mapping-policy enum. Unsupported policy
values fail before any page-table allocation or write.

## 18. Required Host Tests for This Block

`tests/host/TuringPageTableFormatTests.cpp` must cover:

- The 49-bit GPU VA and 47-bit device DMA limits as separate boundaries.
- VA decomposition at every 4 KiB table boundary.
- Root, upper, middle, dual, and leaf index overflow.
- The logical size and alignment of every 4 KiB descriptor level.
- VRAM, coherent-system, and non-coherent-system PDE encodings.
- Absent PDE encoding.
- Dual-PDE low/high placement for a 4 KiB-only child.
- VRAM PTE encoding at zero, one-page, and maximum accepted offsets.
- Host PTE encoding below and at the 47-bit boundary.
- IOVA segment splitting into contiguous 4 KiB PTE inputs.
- Rejection of a 4 KiB page crossing an IOVA segment gap.
- Rejection of unaligned VA, size, VRAM offset, IOVA, and table address.
- Rejection of non-zero kind, sparse, read-only, privileged, and compressed
  policies.
- Checked arithmetic for range ends and PTE address increments.
- Complete zero initialization of unused PDE halves and reserved fields.

The tests operate only on integer wrappers and byte arrays. They do not map
hardware, enable Bus Master, or issue TLB invalidation.

## 19. Backing and Allocation Work Block

The native-format audit established the target encodings but not the storage and
lifetime model. Sections 20-30 define that next block. Sections 31-40 define the
native visibility, TLB invalidation, and root-binding boundary. GSP-RM VMM,
diagnostic, and acceptance work remains after them.

## 20. Evidence Classification for Backing and Allocation

### 20.1 Source-confirmed

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/engine/device/base.c`,
  `nv162_chipset` through the inspected TU11x entries, selects
  `nv50_instmem_new` for Turing instance memory.
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/mmu/base.c`,
  `nvkm_mmu_ptc_get`, requests page-table memory with
  `NVKM_MEM_TARGET_INST`.
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/core/memory.c`,
  `nvkm_memory_new`, dispatches `NVKM_MEM_TARGET_INST` to the instance-memory
  provider.
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/instmem/nv50.c`,
  `nv50_instobj_new`, obtains the underlying object from the VRAM allocator.
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/instmem/nv50.c`,
  `nv50_instobj_acquire`, uses a BAR2 mapping when available and otherwise uses
  the PRAMIN accessors selected by `nv50_instobj_slow`.
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/instmem/nv50.c`,
  `nv50_instobj_release`, executes a write barrier and BAR flush before the CPU
  access interval ends.
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/fb/tu102.c`, `tu102_fb`,
  uses `gp102_ram_new` for the native Turing VRAM allocator.
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/fb/ramgp102.c`,
  `gp102_ram_new`, excludes a 256 KiB low region and a 1 MiB high region from
  its native allocatable range.
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/fb/ram.c`,
  `nvkm_ram_get`, allocates in 4 KiB units, applies a requested page alignment,
  supports head or tail placement, and can require a contiguous result.
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/fb/r535.c`,
  `r535_fb_ram_new`, builds a GSP-backed allocator only from regions returned by
  the GSP path.
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/rm/r535/gsp.c`,
  `r535_gsp_get_static_info_fb`, rejects reserved and protected regions before
  publishing usable GSP framebuffer regions.
- `xnu/iokit/IOKit/IOBufferMemoryDescriptor.h`,
  `IOBufferMemoryDescriptor::inTaskWithOptions`, allocates a kernel buffer with
  explicit direction and alignment and warns that physical contiguity is an
  expensive, discouraged request.
- `xnu/iokit/IOKit/IODMACommand.h`, `withSpecification`, `prepare`,
  `gen64IOVMSegments`, `synchronize`, and `complete`, define the mapped IOVA
  lifecycle used by Gate D and reused for pinned host memory.

### 20.2 Hardware-confirmed

None. No VRAM allocator, page-table write path, host PTE, or TLB operation has
run on the selected target.

### 20.3 Unverified

- The native Turing VRAM-size register and reserved-range constants on the
  exact board and VBIOS.
- Whether BAR2 can be safely initialized through the selected enclosure before
  Gate G.
- Hardware validation of the PRAMIN selector, locking, flush, restoration, and
  read-back sequence defined in Sections 34-35.
- Whether PRAMIN writes require Bus Master enabled.
- Whether native page-table entries can be verified by a reliable read-back.
- Whether Gate F hardware map/unmap can be proven without binding the address
  space to an engine instance.
- The target Apple IOMMU coherency policy and accepted Turing host aperture.
- Whether any provider-visible VRAM range not returned by GSP is safe to use in
  GSP-RM mode.

## 21. Provider-Specific VRAM Inventory

The allocator does not begin from a single `vramSizeBytes` value. It begins from
an immutable provider-produced list of usable and reserved ranges.

Conceptual model:

```c
enum class VramRangeKind : uint32_t {
    Usable,
    LowHardwareReserved,
    VbiosReserved,
    Protected,
    GspWpr2,
    GspNonWprHeap,
    FirmwareWorkspace,
    ProviderUnknown,
};

struct VramRange {
    VramOffsetBytes start;
    uint64_t sizeBytes;
    VramRangeKind kind;
    uint32_t flags;
};
```

The real structure must include fixed-width versioning and reserved fields if
it crosses any internal ABI. The range start and end remain kernel-only.

Rules:

- Every range is half-open: `[start, start + sizeBytes)`.
- Zero-length ranges are rejected.
- Range-end addition is overflow-checked.
- Ranges are sorted and normalized before allocator construction.
- Overlapping ranges with conflicting kinds are rejected.
- Adjacent ranges are merged only when their kind and policy match.
- Unknown gaps are reserved, not assumed usable.
- The allocator is constructed only after all provider reservations exist.
- The inventory becomes immutable for the lifetime of the allocator.
- Provider switching invalidates the complete inventory and requires teardown.

### 21.1 Native Turing inventory

The inspected native Nouveau path obtains total framebuffer size through
`gp102_fb_vidmem_size()` and initializes its allocator with:

```text
low reservation:   256 KiB
high reservation:    1 MiB
usable interval:   [256 KiB, totalSize - 1 MiB)
```

References:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/fb/gp102.c`,
  `gp102_fb_vidmem_size`
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/fb/ramgp102.c`,
  `gp102_ram_new`

This layout is source-confirmed but not yet hardware-confirmed for the target
board. The project must not instantiate the native allocator until:

- The total-size register read is added to a reviewed Gate F MMIO allowlist.
- Its decode is cross-checked against board identity and available VBIOS data.
- The subtraction of both reservations is checked for underflow.
- The resulting usable interval is at least the named diagnostic minimum.
- Any additional ACR, VPR, firmware, BAR, or chipset reservation is accounted
  for.

If those checks fail, native VRAM allocation remains unavailable. The driver
does not fall back to treating all detected VRAM as usable.

### 21.2 GSP-RM inventory

The GSP-backed path does not reuse the native single interval. It uses the
validated static-info framebuffer regions produced after Gate E readiness.

The inspected Nouveau path admits a region only when:

- `reserved` is zero.
- `bProtected` is false.
- The selected region policy accepts its capabilities.

The project initially applies a stricter policy:

- Only explicit usable regions from the selected r570 response are admitted.
- WPR2, non-WPR heap, firmware workspace, protected ranges, and unknown gaps
  remain excluded.
- No range below, between, or above returned regions is inferred as usable.
- Gate E quarantine freezes the inventory and every allocation from it.
- GSP loss does not transfer ownership of the range to the native allocator.

The exact r570 region capability policy remains part of the later GSP-RM Gate F
provider audit.

## 22. VRAM Reservation Ledger

All VRAM exclusions and allocations use one checked ledger. A separate hidden
allocator for page tables is prohibited because it could overlap ordinary
memory objects or GSP reservations.

Required reservation owners include:

- Provider static reservation.
- VBIOS or low hardware reservation.
- Protected or VPR range.
- GSP WPR2.
- GSP non-WPR heap.
- Firmware workspace.
- Native page-table backing.
- Future instance and channel objects.
- General Gate F VRAM object.

Each live allocation record contains:

- Generated allocation handle and generation.
- Provider generation.
- Reservation owner.
- Requested bytes.
- Committed bytes after alignment.
- Required alignment bytes.
- Hidden VRAM offset.
- Lifecycle state.
- Mapping reference count.
- Page-table child reference count when applicable.
- Quarantine flag.

The ledger never exposes the offset through a UserClient or normal log.

### 22.1 Allocation direction

`nvkm_ram_get()` supports allocation from either the head or tail of the free
range. Nouveau uses tail placement for native instance memory. The project
records that as a source behavior, not a universal hardware requirement.

Initial policy:

- General Gate F VRAM objects allocate from the low end of a usable region.
- Native page-table objects allocate from the high end of the provider's
  general usable range.
- Static provider reservations remain outside both pools.
- The two allocation classes still share one collision-checking ledger.
- Allocation direction does not relax alignment or overlap validation.

This separation makes allocator corruption easier to detect but is not a
security boundary.

### 22.2 Allocation unit and alignment

The allocator uses 4 KiB units, matching `NVKM_RAM_MM_SHIFT == 12` in the
inspected Nouveau allocator and the initial Gate F GPU page size.

Rules:

- Requested size is non-zero and rounded up with checked arithmetic.
- Required alignment is a non-zero power of two.
- Initial general objects require at least 4 KiB alignment.
- Initial page-table objects require the descriptor alignment from Section 13.
- No alignment may be silently reduced.
- An allocation cannot span two provider regions.
- Gate F requires one contiguous VRAM interval per object.
- Fragmented multi-node VRAM objects are deferred.

## 23. `VramAllocator` State and Operations

State model:

```text
Empty
  -> InventoryValidated
  -> StaticReservationsInstalled
  -> Ready
  -> Offline
  -> Drained
```

`Ready` is reached only when every usable and reserved range has passed overlap,
alignment, and bounds validation.

Operations are limited to:

```text
reserveStaticRange()
allocateContiguous()
retainMappingReference()
releaseMappingReference()
markQuarantined()
freeAllocation()
snapshot()
```

Rules:

- All mutations run under one documented allocator lock or serialized device
  lifecycle context.
- Allocation does not perform MMIO, IOMMU preparation, or TLB invalidation.
- Free rejects an object with mapping or child references.
- Free is idempotent only for the same handle generation and terminal state.
- A stale or cross-provider handle is rejected.
- Offline prevents new allocations but permits safe reverse cleanup.
- Quarantined allocations are never returned to the free tree.
- Allocator destruction fails closed if any non-static live allocation remains.

## 24. Native Page-Table Backing

The native provider uses VRAM-resident page-table backing to match the inspected
Turing Nouveau path. This is distinct from a host `IODMACommand` buffer.

Required object shape:

```c
struct NativePageTableBacking {
    VramAllocationHandle allocation;
    VramOffsetBytes vramOffset;
    uint32_t logicalSizeBytes;
    uint32_t committedSizeBytes;
    uint32_t requiredAlignmentBytes;
    uint16_t level;
    uint16_t providerGeneration;
    PageTableBackingState state;
};
```

The exact implementation must not retain both an unchecked raw integer and a
typed offset as independent sources of truth.

### 24.1 Sizes for the initial 4 KiB path

| Table | Logical bytes | Committed bytes | Required alignment |
| --- | ---: | ---: | ---: |
| Root PGD | 32 | 4096 | 4096 |
| Upper PGD | 4096 | 4096 | 4096 |
| Middle PGD | 4096 | 4096 | 4096 |
| Dual PGD | 4096 | 4096 | 4096 |
| Small-page table | 4096 | 4096 | 4096 |

The root logical size follows the four eight-byte entries in Section 13. Gate F
commits a full 4 KiB allocator unit to keep ownership and future root-binding
alignment explicit.

Rules:

- The complete committed allocation is initially zero.
- Only logical bytes may contain active PDE or PTE values.
- Padding remains zero and is included in diagnostic read-back checks when a
  safe read path exists.
- A table cannot be linked into a parent before initialization completes.
- A child table holds one reference from every live parent pointer.
- A table cannot return to the allocator until all parent references are gone
  and the required TLB invalidation has completed.

### 24.2 No initial page-table cache

Nouveau contains page-table caching and suballocation in `nvkm_mmu_ptc_get()`
and `nvkm_mmu_ptp_get()`. Gate F does not initially reproduce them.

Reasons:

- The 4 KiB-only path does not require the 256-byte LPT suballocator.
- Reuse before the write and invalidation model is hardware-verified increases
  stale-entry risk.
- Direct ownership makes partial-failure cleanup auditable.

Each page-table backing is therefore allocated and freed as one explicit 4 KiB
ledger allocation. Caching is a later optimization with separate zeroing and
stale-TLB tests.

## 25. Native Page-Table CPU Access

Nouveau brackets page-table accesses with `nvkm_kmap()` and `nvkm_done()`.
For Turing VRAM-backed instance memory, the inspected implementation chooses:

1. A BAR2 CPU mapping when the BAR2 VMM can map the object.
2. Otherwise a PRAMIN slow path that selects a VRAM window and accesses the
   BAR0 aperture.
3. A write barrier and BAR flush when the access interval ends.

References:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/instmem/nv50.c`,
  `nv50_instobj_kmap`, `nv50_instobj_acquire`, and `nv50_instobj_release`
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/bar/tu102.c`,
  `tu102_bar_bar2_init` and `tu102_bar_bar2_wait`
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/bar/g84.c`,
  `g84_bar_flush`

### 25.1 Gate F access decision

Gate F does not assume that either upstream access path is already safe on
macOS.

- General BAR2 initialization is deferred until its VMM, root, register writes,
  wait condition, and teardown are independently audited.
- Arbitrary PRAMIN access is prohibited.
- CPU writes to page-table VRAM require a dedicated
  `NativePageTableAccessProvider` with a fixed operation set.

The selected initial design is a bounded PRAMIN page-table writer because it
avoids exposing a general CPU mapping of VRAM. Hardware execution remains
blocked until the target validation items in Section 25.2 are complete.

### 25.2 PRAMIN evidence status

Sections 32-35 now establish the source provenance, bounded selector policy,
store order, arm64 MMIO barrier, PRAMIN read flush, read-back, and restoration
model. They also explain why the first implementation does not use the
`g84_bar_flush()` write to `0x00070000`.

Hardware enablement still requires:

- Verification that the target BAR0 mapping covers every allowlisted offset.
- Verification that the selector and PRAMIN aperture behave as published on the
  selected board and enclosure.
- Confirmation that Bus Master may remain disabled.
- Reliable bounded read-back without transport faults or stale-window aliasing.
- Target measurement for any diagnostic deadline.
- Proof that selector restoration remains valid across the complete lifecycle.

### 25.3 Closed access interface

The access provider accepts page-table objects and bounded entry operations,
not arbitrary VRAM or BAR offsets:

```text
zeroTable(backing)
writePte64(backing, entryIndex, value)
writePde64(backing, entryIndex, value)
writeDualPde(backing, entryIndex, lowValue, highValue)
readTableForValidation(backing, boundedOutput)
finishWriteBatch(backing)
```

Rules:

- The backing handle determines the hidden VRAM range.
- The entry index is checked against logical table entries.
- Offset multiplication and addition are checked.
- Writes cannot escape the committed allocation.
- Only MMU code can open an access interval.
- UserClient code cannot supply values, addresses, offsets, or entry counts.
- A batch preserves the first write or flush failure.
- The provider serializes all PRAMIN window changes.
- A flush timeout prevents the table from becoming visible or reusable.

### 25.4 Dual-PDE write ordering

The inspected Nouveau `VMM_WO128` helper writes the low 64-bit half before the
high 64-bit half, and each 64-bit half is written as two 32-bit stores. This is
source behavior, not proof of atomic 128-bit visibility.

For a new 4 KiB-only dual PDE:

- The low large-page half remains zero.
- The high small-page half is written only after the child SPT is initialized.
- The parent is not considered published until `finishWriteBatch()` succeeds.
- No concurrent mapping operation may observe or modify the same dual PDE.

The publication and unmap ordering is defined in Sections 37 and 38. Gate F
still does not claim atomic 128-bit visibility; safety depends on serialization,
the unbound address-space boundary, visibility verification, and invalidation.

## 26. Pinned Host-Memory Object

Pinned host memory extends the Gate D `DmaBuffer` and `DmaMapping` lifecycle.
It does not introduce user-provided or pageable memory.

Object ownership:

```text
PinnedHostMemory
  +-- IOBufferMemoryDescriptor
  +-- IODMACommand
  +-- bounded normalized IOVA segment array
  +-- CPU access state
  +-- GPU mapping reference count
```

Initial allocation policy:

- Allocate in `kernel_task` using a public target-KDK
  `IOBufferMemoryDescriptor` API.
- Use a fixed, non-pageable kernel-owned buffer.
- Use explicit `kIODirectionInOut` because the first memory object is eligible
  for future GPU read and write tests.
- Request at least 4 KiB CPU virtual alignment.
- Do not request physical contiguity.
- Do not request `kIOMemoryKernelUserShared` in Gate F.
- Zero the complete requested range before IOVA publication.
- Keep size immutable after the DMA command is prepared.

The CPU allocation alignment is not proof of IOVA alignment or contiguity. Both
are validated from generated IOVA segments.

## 27. Host IOVA Preparation and Normalization

The initial command specification reuses the Gate D policy:

```text
output segment:     kIODMACommandOutputHost64
address width:      47 bits
mapping type:       IODMACommand::kMapped
alignment:          at least 4096 bytes
descriptor assign:  auto-prepare disabled
```

Exact maximum transfer size, maximum segment size, and segment count are named
implementation constants. They remain bounded even if IOKit permits larger
values.

### 27.1 Preparation sequence

1. Allocate and zero the host buffer.
2. Create one `IODMACommand` with the reviewed provider mapper.
3. Assign the descriptor with auto-prepare disabled.
4. Confirm Bus Master state satisfies the active provider plan.
5. Call `prepare()` for the exact immutable range from an allowed blocking
   context.
6. Query and verify the prepared offset and length when supported.
7. Generate every segment with `gen64IOVMSegments()`.
8. Validate and normalize the complete segment list.
9. Publish the object as GPU-mappable only after all checks succeed.

No GPU PTE is written during this sequence.

### 27.2 Normalized segment form

```c
struct NormalizedIovaSegment {
    AppleIova start;
    uint64_t lengthBytes;
    uint64_t objectOffsetBytes;
};
```

Normalization rules:

- Preserve original segment order.
- Require exact, gap-free coverage of the prepared object offsets.
- Reject zero-length segments.
- Reject address or object-offset overflow.
- Require every segment start to be 4 KiB aligned.
- Require every segment length to be a multiple of 4 KiB.
- Require the last byte of every segment below `1ULL << 47`.
- Merge adjacent segments only when both IOVA and object offsets are exactly
  adjacent.
- Keep a strict maximum normalized segment count.
- Store raw IOVA values only in the kernel object.

These rules are stricter than the generic Gate D segment validator because the
result must describe complete 4 KiB GPU PTE pages.

### 27.3 Apple 16 KiB pages and 4 KiB GPU PTEs

The normalized list is expanded into 4 KiB page descriptors only after segment
validation:

```text
segment start + 0x0000 -> GPU page 0
segment start + 0x1000 -> GPU page 1
segment start + 0x2000 -> GPU page 2
segment start + 0x3000 -> GPU page 3
```

A 16 KiB CPU allocation may therefore produce four GPU PTE inputs. The code
must not assume that every CPU page maps to one IOVA segment or that adjacent
CPU pages produce adjacent IOVAs.

For each 4 KiB page descriptor:

- The complete interval lies inside one normalized segment.
- Address addition is checked.
- Object offset is checked against the immutable object size.
- The descriptor retains the parent mapping generation.
- A stale descriptor is rejected after mapping completion or recreation.

## 28. Host-Memory Lifetime and Synchronization

State model:

```text
Allocated
  -> Zeroed
  -> DescriptorAssigned
  -> IovaPrepared
  -> SegmentsValidated
  -> GpuMappable
  -> GpuMapped
  -> UnmapPending
  -> GpuUnmapped
  -> MappingCompleted
  -> Released
```

Rules:

- Every successful `IODMACommand::prepare()` has exactly one matching
  `complete()`.
- `complete()` is forbidden while any GPU PTE references the object.
- CPU buffer release is forbidden while the DMA command owns the descriptor.
- A mapping reference is acquired before PTE preparation begins.
- A mapping reference is dropped only after PTE removal and successful TLB
  invalidation.
- Device loss or uncertain invalidation quarantines the descriptor, command,
  prepared mapping, and normalized segments.
- Quarantine intentionally prevents `complete()` and buffer release.

The exact calls that make CPU writes visible before a GPU read and GPU writes
visible before a CPU read remain unverified. `IODMACommand::synchronize()` and
`IOMemoryDescriptor::performOperation()` are source-confirmed candidates, but
the selected call, direction, and aperture policy require target KDK and
hardware validation.

Gate F host-only and mock tests may validate synchronization state transitions.
They do not prove coherent GPU access.

## 29. Allocation and Backing Failure Matrix

| Highest reached state | Required cleanup |
| --- | --- |
| Inventory parsed | Discard temporary ranges; no allocator exists |
| Static reservations installed | Destroy allocator only if no allocation was published |
| VRAM range allocated | Return range if unreferenced and not quarantined |
| Page table zeroed but unlinked | End access batch, then free backing |
| Child page table linked | Clear parent pointer, invalidate, then free child |
| Host buffer allocated | Zero as required and release descriptor |
| DMA command created | Release command, then host buffer |
| Descriptor assigned | Clear descriptor, release command and buffer |
| IOVA prepared | Complete, clear, release command and buffer |
| Host PTE installed | Remove PTE, invalidate, then complete and release |

Cross-cutting rules:

- Preserve the first meaningful failure while attempting only safe cleanup.
- Do not clear or free a parent or child table when its visibility is unknown.
- Do not return VRAM to the allocator after a failed required BAR flush or TLB
  invalidation.
- Do not complete an Apple IOMMU mapping while a PTE may reference its IOVA.
- Do not convert an uncertain state into a clean shutdown claim.
- Cleanup is serialized and idempotent for partially initialized objects.
- Quarantined objects remain visible in sanitized retained-resource counts.

## 30. Required Tests for This Block

### 30.1 VRAM inventory and allocator tests

`tests/host/VramAllocatorTests.cpp` must cover:

- Native low and high reservations with exact boundary allocations.
- Total-size subtraction and range-end overflow.
- Multiple GSP usable regions separated by reserved gaps.
- Reserved, protected, WPR2, non-WPR, and unknown range exclusion.
- Overlap, duplicate, unsorted, zero-length, and conflicting range rejection.
- Head allocation for general objects and tail allocation for page tables.
- 4 KiB and larger power-of-two alignment.
- No allocation spanning two provider regions.
- Exact fit, exhaustion, free, coalescing, stale handle, and double-free cases.
- Mapping and child references preventing free.
- Quarantine preventing reuse.
- Provider-generation mismatch.

### 30.2 Page-table backing tests

`tests/host/NativePageTableBackingTests.cpp` must cover:

- Logical and committed sizes for every initial table level.
- Zeroed padding outside the root's 32 logical bytes.
- Entry index and byte-offset overflow.
- Parent and child reference transitions.
- No cache reuse in the initial implementation.
- Flush failure preventing publication or reuse.
- Dual-PDE low/high write-batch construction.
- Read-back mismatch entering an error state.

`tests/mock/NativePageTableAccessTests.cpp` injects failure after window select,
each 32-bit store, read-back, barrier, BAR flush request, and BAR flush timeout.
It verifies serialization, first-error preservation, and no backing reuse after
uncertain visibility.

### 30.3 Pinned host-memory tests

`tests/host/PinnedHostMemoryTests.cpp` must cover:

- Immutable size and direction policy.
- 47-bit address boundary validation.
- Unaligned segment start and length rejection.
- Complete coverage by one and multiple segments.
- Gap, overlap, repeated offset, zero length, and no-progress rejection.
- Safe adjacent-segment merging.
- 16 KiB range expansion into four 4 KiB page descriptors.
- A 4 KiB page crossing a segment boundary.
- Segment-count and arithmetic limits.
- Stale mapping generation rejection.

`tests/mock/PinnedHostMemoryLifecycleTests.cpp` injects failure after allocation,
command creation, descriptor assignment, prepare, each segment-generation call,
normalization, PTE reference acquisition, unmap, invalidation, complete, and
descriptor clear.

It verifies that `complete()` never occurs while a simulated PTE reference is
live.

## 31. Native Visibility and Invalidation Work Block

Sections 32-40 define the native Turing path from CPU page-table writes through
targeted TLB invalidation and safe backing release. They do not authorize FIFO,
channel, engine, or copy submission.

## 32. Evidence Classification for Visibility and Invalidation

### 32.1 Source-confirmed

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/instmem/nv50.c`,
  `nv50_instmem_set_bar0_window_addr`, selects a PRAMIN window with BAR0 offset
  `0x001700` and 64 KiB units.
- The same file, `nv50_instobj_wr32_slow` and `nv50_instobj_rd32_slow`, splits a
  VRAM address into a 64 KiB window base and an in-window PRAMIN offset.
- `nvidia-open/src/common/inc/swref/published/maxwell/gm107/dev_bus.h` defines
  `NV_PBUS_BAR0_WINDOW`, its 24-bit base field, the video-memory target, and a
  16-bit base shift. The selected Turing HAL continues to dispatch to
  `kbusSetBAR0WindowVidOffset_GM107` and
  `kbusGetBAR0WindowVidOffset_GM107` in
  `nvidia-open/src/nvidia/generated/g_kern_bus_nvoc.c`.
- `nvidia-open/src/common/inc/swref/published/turing/tu102/dev_ram.h` defines the
  PRAMIN data aperture as BAR0 range `[0x00700000, 0x00800000)`.
- `nvidia-open/src/nvidia/src/kernel/gpu/bus/arch/maxwell/kern_bus_gm107.c`,
  `kbusSetBAR0WindowVidOffset_GM107`, validates 64 KiB alignment, selects the
  video-memory target, and caches the current window.
- The same file, `kbusMemAccessBar0Window_GM107`, bounds each access against the
  PRAMIN aperture, writes the low 32-bit word before the high word for a 64-bit
  value, and restores a temporarily changed window outside BAR2 bootstrap.
- `nvidia-open/src/nvidia/src/kernel/gpu/bus/arch/volta/kern_bus_gv100.c`,
  `kbusFlushSingle_GV100`, and the corresponding GM107 implementation state
  that reading a valid PRAMIN window flushes prior PRAMIN writes to framebuffer
  memory.
- `xnu/libkern/libkern/OSAtomic.h`, `OSSynchronizeIO`, defines ordering for
  non-cached memory-mapped I/O. On arm64,
  `xnu/osfmk/arm64/machine_routines.c` implements it as `dsb sy`.
- `iopcifamily/IOPCIDeviceMappedIO.cpp` brackets mapped PCI reads and writes with
  `OSSynchronizeIO()` on non-x86 targets.
- `nvidia-open/src/common/inc/swref/published/turing/tu102/dev_vm.h` defines the
  Turing virtual-function MMU invalidate register group at offsets `0x30a0`,
  `0x30a4`, and `0x30b0`, its 4 KiB PDB alignment, video-memory aperture,
  all-VA, all-PDB, hub-only, sysmembar, acknowledgement, cache-level, and
  trigger fields.
- That header defines `NV_VIRTUAL_FUNCTION_FULL_PHYS_OFFSET` with physical base
  `0x00b80000`. `gpuGetVirtRegPhysOffset_TU102` in
  `nvidia-open/src/nvidia/src/kernel/gpu/arch/turing/kern_gpu_tu102.c` selects
  that base for a bare-metal PF. The resulting physical offsets are
  `0x00b830a0`, `0x00b830a4`, and `0x00b830b0`, matching Nouveau.
- `nvidia-open/src/nvidia/src/kernel/gpu/mmu/arch/turing/kern_gmmu_tu102.c`,
  `kgmmuCommitTlbInvalidate_TU102`, writes one PDB when all-PDB is clear,
  triggers invalidation, and polls the trigger field until it clears or a
  bounded timeout or device-loss condition occurs.
- The same file, `kgmmuSetPdbToInvalidate_TU102`, encodes the PDB address after
  a 12-bit shift and includes the PDB aperture.
- The same file, `kgmmuSetTlbInvalidateMembarWarParameters_TU102`, requires the
  Turing invalidate unit's sysmembar and global acknowledgement fields for PTE
  downgrades.
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/mmu/vmm.c`,
  `nvkm_vmm_iter`, flushes after a completed PTE/PDE update batch, and
  `nvkm_vmm_unref_pdes` flushes before cached page-table backing is released.
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/mmu/vmmtu102.c`,
  `tu102_vmm_flush`, serializes invalidates with the MMU mutex, selects the VMM
  root PDB for an ordinary address space, triggers all-VA invalidation, and
  waits for the trigger bit to clear.
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/mmu/vmmgv100.c`,
  `gv100_vmm_join`, writes the VMM root and VA limit into an instance block and
  initializes its engine mask and cloned PDB entries.
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/engine/fifo/chan.c`,
  `nvkm_chan_new_`, performs that join only after allocating a channel instance
  block. `nvkm_chan_del` removes the VMM binding before freeing the instance.
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/engine/fifo/tu102.c`, `tu102_chan`,
  uses the VMM-bearing `gf100_chan_inst`; those FIFO and channel operations are
  owned by Gate G, not Gate F.

### 32.2 Hardware-confirmed

None. No PRAMIN selector, PRAMIN read-back, TLB invalidate, or channel instance
binding has run on the selected Mac, enclosure, and Turing board.

### 32.3 Unverified

- Whether the target Mac and enclosure permit PRAMIN access and TLB invalidation
  with Bus Master disabled.
- Whether the published selector width accepts the complete selected board's
  usable VRAM range without an additional generation-specific constraint.
- Whether `OSSynchronizeIO()` plus the PRAMIN read is sufficient for this exact
  PCIe and Thunderbolt path, or whether a further target-KDK primitive is
  required.
- Whether every page-table write can be read back reliably before invalidation.
- The production timeout values for PRAMIN visibility and TLB invalidation.
- Whether an unbound address-space PDB may be targeted safely on the selected
  hardware before a channel instance references it.
- Whether TLB invalidate completion remains observable while Bus Master is
  disabled.
- The `0x00070000` UFLUSH write and completion semantics on Turing. The offset
  is source-visible but is not selected by the initial PRAMIN writer.

## 33. Native Register Provenance and Allowlist

The Gate F native hardware diagnostic uses a dedicated write allowlist. It must
not reuse the Gate B read allowlist or expose a generic MMIO helper.

| Purpose | BAR0 offset | Width | Allowed operation | Provenance |
| --- | ---: | ---: | --- | --- |
| PRAMIN window selector | `0x001700` | 32 | Read and masked write | `NV_PBUS_BAR0_WINDOW`; GM107/Turing HAL dispatch |
| PRAMIN data aperture | `0x00700000`-`0x007fffff` | 32 | Bounded read and write | Turing `NV_PRAMIN`; upstream PRAMIN accessors |
| Target PDB low | `0x00b830a0` | 32 | Write | Turing `MMU_INVALIDATE_PDB` plus PF physical base |
| Target PDB high | `0x00b830a4` | 32 | Write | Turing `MMU_INVALIDATE_UPPER_PDB` plus PF physical base |
| Invalidate command | `0x00b830b0` | 32 | Write and poll read | Turing `MMU_INVALIDATE` plus PF physical base |

Rules:

- Every offset and width is validated against BAR0 length before access.
- The selector write changes only the base and target fields owned by the
  reviewed helper. Unknown bits are not invented or copied from user input.
- The initial selector target is video memory only.
- The PRAMIN data address is derived from a validated page-table backing and
  entry index. No caller supplies a BAR offset.
- TLB invalidation accepts only a live native `GpuAddressSpace` root. It does
  not accept a raw PDB address.
- The MMIO wrappers are private to the native provider and unavailable from any
  UserClient selector.
- Unowned selector bits are preserved. If the writable mask cannot classify an
  observed bit, the diagnostic fails before mutation rather than adapting.
- The UFLUSH register at `0x00070000` is not in the initial write allowlist.

## 34. Bounded PRAMIN Page-Table Writer

The initial native access provider uses the PRAMIN slow path only. General BAR2
initialization remains deferred.

### 34.1 Address decomposition

For a validated VRAM page-table byte address:

```text
windowBaseBytes = address & ~0xffff
windowOffset    = address &  0xffff
bar0DataOffset  = 0x00700000 + windowOffset
selectorBase    = windowBaseBytes >> 16
selectorTarget  = VID_MEM
```

Although the hardware PRAMIN aperture is 1 MiB, the selector is managed in
64 KiB units. A write batch is split at every 64 KiB selector boundary so a
single selector value is never assumed to cover the next unit.

Validation requires:

- The complete table access lies inside its committed VRAM allocation.
- The derived window base is 64 KiB aligned.
- The selector base fits the published base field.
- The in-window offset and access width fit within one 64 KiB selector unit.
- Every access is 32-bit aligned.
- Addition of the data-aperture base and offset cannot overflow.

### 34.2 Serialization and window ownership

One provider lock serializes all PRAMIN window changes, page-table accesses,
read-back, and restoration. The lock order is:

```text
device lifecycle command gate
  -> native MMU address-space lock
  -> PRAMIN window lock
```

The TLB invalidate lock is never acquired while holding the PRAMIN window lock.
The writer completes visibility and restores the selector before invalidation.

At the beginning of each access interval:

1. Read and record the complete selector register and its owned fields.
2. Validate the value against the approved writable and preserve masks.
3. Program the required video-memory base if it differs.
4. Read the selector back and verify the owned fields.

At the end, restore the prior owned fields with a masked write while preserving
the current unowned bits, then verify the owned fields. A failed restore
quarantines the native provider because later PRAMIN users could otherwise
access the wrong VRAM range.

### 34.3 Entry store order

The source-confirmed store order is:

```text
64-bit entry:  low 32 bits, then high 32 bits
128-bit entry: low 64-bit half, then high 64-bit half
```

Gate F preserves that order but does not claim atomic visibility. Safety comes
from serialized address-space mutation and the absence of any channel instance
binding while Gate F runs.

For removal or replacement of a previously valid entry:

1. Write the complete zero or replacement entry in the reviewed order.
2. Finish and verify the PRAMIN write batch.
3. Issue the required targeted TLB invalidation.
4. Release child or memory references only after successful completion.

Concurrent updates to one PDE or PTE are prohibited.

## 35. Page-Table Write Visibility

`finishWriteBatch()` is a real lifecycle boundary, not a logging operation.
The initial sequence is:

1. Finish all ordered 32-bit PRAMIN stores.
2. Call `OSSynchronizeIO()` to order non-cached MMIO on arm64.
3. While the PRAMIN window remains valid, read one bounded 32-bit word from the
   selected page-table allocation to flush prior PRAMIN writes to framebuffer
   memory.
4. Call `OSSynchronizeIO()` after the read.
5. Read back every modified entry for the diagnostic implementation, subject to
   a named bounded entry-count limit.
6. Compare the exact 64-bit or 128-bit values and all required zero padding.
7. Restore and verify the previous selector.

The flush read is chosen from inside the same live backing allocation. It is not
an arbitrary read of VRAM offset zero. The source says any valid PRAMIN window
can flush prior writes; the stricter same-allocation rule reduces alias risk.

The following outcomes prevent publication:

- Selector verification failure.
- PRAMIN data read returning an inaccessible or transport-failure pattern when
  the diagnostic can distinguish one.
- Entry read-back mismatch.
- Selector restoration failure.
- Device detachment or lifecycle transition during the batch.

The affected page-table backing and address space enter quarantine. The driver
does not attempt to repair a partially visible table through a different path.

The Nouveau `g84_bar_flush()` write to `0x00070000` is not copied into the first
implementation. NVIDIA's Turing-selected bus HAL gives direct provenance for a
PRAMIN read flush, while the UFLUSH field-level command and completion bits are
not present in the inspected Turing published headers.

## 36. Turing Targeted TLB Invalidation

The initial provider operation is conceptually:

```text
invalidateAddressSpace(
    NativeAddressSpaceHandle addressSpace,
    TlbUpdateClass updateClass)
```

It accepts no raw PDB, register value, scope flags, or timeout from a client.

### 36.1 PDB selection and encoding

For the native 4 KiB-only path:

- The target PDB is the live root page-table VRAM offset owned by the address
  space.
- The PDB aperture is video memory.
- The PDB address is 4 KiB aligned.
- The address is encoded after a 12-bit shift into the low and upper PDB
  registers using the published field widths.
- `ALL_PDB` is false.
- BAR2's alternate `vmm->rm.bar2_pdb` path is not used.
- The root provider generation must match the active native provider.

### 36.2 Command policy

The initial invalidation covers all VA for one PDB. Range-targeted invalidation
is deferred.

Base command fields:

```text
ALL_VA      = true
ALL_PDB     = false
HUBTLB_ONLY = false
REPLAY      = none
USE_PASID   = false
USE_SIZE    = false
CACHE_LEVEL = all
TRIGGER     = true
```

For any removal, permission reduction, target replacement, or cleanup that can
remove device access, `TlbUpdateClass::Downgrade` additionally requires:

```text
SYS_MEMBAR = true
ACK        = globally
```

Initial map publication uses the closed `Upgrade` policy without sysmembar or
global acknowledgement, matching the inspected generic NVIDIA path. Downgrade
fields are mandatory only for removal or access reduction. The implementation
does not copy Nouveau's minimal `0x80000001` literal; it builds each approved
field from the published Turing definitions.

### 36.3 Serialization and completion

One native MMU invalidate lock serializes all three invalidate registers across
all native address spaces.

Sequence:

1. Reject the operation if provider state is not ready or is quarantined.
2. Poll the trigger field until no prior invalidate is pending.
3. Program low PDB and upper PDB.
4. Order the PDB writes before the trigger write with the selected MMIO helper.
5. Write the closed command value with `TRIGGER = true`.
6. Poll the trigger field until it clears.
7. Stop on device loss, reset transition, provider generation change, or the
   named deadline.

Nouveau's two-second polling bound and NVIDIA's platform-dependent
`GPU_TIMEOUT_DEFAULT` are source behaviors, not the project timeout. The project
uses named constants only after target measurement. Until then, the hardware
diagnostic requires an explicit development-only timeout argument constrained
to a reviewed minimum and maximum; production enablement remains blocked.

Completion means only that the trigger field cleared. It does not prove a GPU
engine successfully consumed the page tables.

### 36.4 Failure state

Any prior-pending timeout, completion timeout, MMIO read failure, device loss,
or unexpected lifecycle transition causes one device-lost or provider-
quarantined transition.

After such a failure:

- No affected PTE, PDE, page table, VRAM object, host IOVA mapping, or address
  space may be reused or released.
- No second invalidate is issued as an unbounded recovery loop.
- All waiters receive the same terminal error.
- Sanitized diagnostics record the phase, register purpose, elapsed time, and
  retained-resource counts, but no raw addresses or register contents.

## 37. Native Map Publication Sequence

One mapping transaction runs under the address-space lock:

1. Validate memory ownership, provider generation, VA range, backing range,
   aperture policy, alignment, and checked arithmetic.
2. Reserve the fixed kernel-selected GPU VA range.
3. Acquire the memory object's mapping reference.
4. Allocate every missing child page table without publishing a parent pointer.
5. Zero each new table and complete its PRAMIN visibility batch.
6. Encode leaf PTEs into host-only temporary values.
7. Write and finish the leaf PTE batch.
8. Link each initialized child into its parent from leaf toward root, finishing
   visibility at every parent batch.
9. Issue one targeted all-VA invalidate for the address-space PDB.
10. Publish the mapping as `InstalledInactive`.

Rules:

- No software mapping record becomes visible before invalidation succeeds.
- A host-memory mapping remains prepared throughout the transaction.
- The transaction distinguishes private new tables from entries in tables that
  are already linked to the root.
- A failure before any root-reachable entry is modified may free private
  unlinked tables after the PRAMIN access interval closes cleanly.
- A leaf PTE written into an already linked table is root-reachable even when no
  new parent pointer was written in this transaction.
- A failure after any root-reachable entry changes requires clearing the changed
  entries followed by successful visibility and invalidation before normal
  rollback is allowed.
- If rollback visibility or invalidation fails, every possibly referenced
  object is quarantined.
- Gate F does not create or update an instance block, engine mask, USERD,
  GPFIFO, runlist, or doorbell.

## 38. Native Unmap and Destroy Ordering

### 38.1 Mapping unmap

1. Transition the mapping to `UnmapPending` and reject new references.
2. Write zero to every leaf PTE in the mapping.
3. Finish and verify the PRAMIN write batch.
4. Clear now-unused parent pointers from leaf toward root.
5. Finish and verify each parent batch.
6. Issue a targeted downgrade invalidate with sysmembar and global
   acknowledgement.
7. Only after success, release mapping references and empty child tables.
8. For pinned host memory, allow `IODMACommand::complete()` only after its last
   mapping reference is gone.
9. Release the GPU VA reservation and mark the mapping `Released`.

The implementation may batch PTE clears, but it must not release any backing
between the first clear and successful invalidation.

### 38.2 Address-space destroy

Normal destruction requires no Gate G binding and no live mapping.

```text
reject new maps
  -> unmap every mapping
  -> verify mapping table empty
  -> targeted final invalidate
  -> release non-root child tables
  -> release root backing
  -> release VA allocator state
  -> ProviderDestroyed
```

The final invalidate is retained even for an unbound address space because the
MMU may have accepted earlier software-issued invalidates or cached entries.
If it cannot complete, the complete address space remains quarantined.

### 38.3 Device loss and shutdown

If hardware stop or invalidation is uncertain, shutdown must not clear entries
and then free their backing. It instead:

- Stops new map and unmap requests.
- Marks every native address space and mapping quarantined.
- Retains page-table VRAM, mapped memory objects, prepared Apple IOVAs, and the
  VRAM inventory ledger.
- Disables and drains later-Gate submission paths if they exist.
- Disables Bus Master only in the global order defined by the active Gate plan.
- Releases only resources proven unreachable by the GPU.

## 39. Root Ownership and Gate G Binding Boundary

Each native `GpuAddressSpace` exclusively owns one root page-table backing from
creation through provider destruction. The root address is never global state
and is never exposed outside the native MMU provider.

Gate F may build, read back, and invalidate this root while it is unbound.
`BindingEligible` means only:

- The root and all linked tables passed visibility checks.
- Every mapping is `InstalledInactive`.
- No invalidate is pending.
- The provider is ready and not quarantined.

It does not mean an engine can address the mappings.

Gate G must separately define and verify:

- Allocation and zeroing of a 4 KiB channel instance block.
- `gp100_vmm_join` and `gv100_vmm_join` fields at `0x200`, `0x208`, `0x21c`,
  `0x298`, `0x29c`, and the cloned PDB region starting at `0x2a0`.
- Instance-block visibility before FIFO binding.
- Engine-mask construction for the selected copy engine.
- Channel block, stop, preempt, remove, VMM part, and instance release order.

No Gate F diagnostic writes those instance-block fields. This prevents a
page-table test from accidentally making the address space executable by an
engine.

## 40. Required Tests for This Block

### 40.1 PRAMIN writer tests

`tests/host/NativePraminAddressTests.cpp` must cover:

- 64 KiB selector decomposition and every boundary crossing.
- Published selector field width and VRAM-range rejection.
- PRAMIN aperture start, end, width, and overflow checks.
- Table allocation and logical-entry bounds.
- 64-bit low-then-high and 128-bit low-half-then-high-half store plans.
- Window restoration of prior owned fields while preserving unowned bits.
- Rejection of system-memory target and unknown selector bits.

`tests/mock/NativePraminVisibilityTests.cpp` injects failure after selector
read, selector write, selector read-back, every data store, each synchronize,
flush read, entry read-back, and selector restore. It verifies:

- One serialized window owner.
- No invalidate while the window lock is held.
- No publication after a mismatch.
- First-error preservation.
- Quarantine after uncertain visibility or restore.

### 40.2 TLB invalidation tests

`tests/host/TuringTlbInvalidateEncodingTests.cpp` must cover:

- PF physical offset derivation for all three register addresses.
- 4 KiB PDB alignment and low/upper field splitting.
- VRAM aperture encoding.
- One-PDB versus all-PDB command construction.
- All-VA, hub-only, replay, PASID, size, cache-level, sysmembar, global ACK,
  and trigger fields.
- Closed command-policy rejection of unknown update classes.
- No raw PDB or command value in the public provider interface.

`tests/mock/TuringTlbInvalidationLifecycleTests.cpp` injects:

- A prior invalidate that clears normally or reaches the deadline.
- Failure after each PDB register write.
- Trigger write failure.
- Completion after zero, one, and many polls.
- Device loss, reset, provider-generation change, and timeout during polling.
- A nested invalidate attempt while the invalidate lock is held.

It verifies one terminal transition, no resource release after uncertain
completion, and sanitized event output.

### 40.3 Mapping and root-lifetime tests

`tests/mock/NativeGpuVmVisibilityLifecycleTests.cpp` injects failure after each
step in Sections 37 and 38. It must prove:

- Child initialization precedes parent publication.
- Every published write batch completes before invalidation.
- No mapping reaches `InstalledInactive` before invalidate completion.
- No child, root, VRAM object, or prepared IOVA is released before successful
  unmap invalidation.
- An unlinked table can be freed after a clean access interval.
- A linked table is quarantined when rollback invalidation fails.
- Address-space destruction is idempotent after partial initialization.
- Gate F never calls an instance-block, FIFO, channel, USERD, GPFIFO, or engine
  binding mock.

## 41. Remaining Work After Native Visibility and Invalidation

The next Gate F work must define:

- The exact host coherent or non-coherent PTE aperture and Apple cache
  synchronization policy.
- The r570 GSP-RM VASPACE, allocation, map, unmap, and destroy path as a
  separate provider implementation.
- Gate F diagnostic ABI, stable event IDs, hardware tools, acceptance criteria,
  and deferred test record.
- The target-hardware procedure that validates PRAMIN visibility and an unbound
  PDB invalidate with Bus Master disabled before enabling native hardware map
  and unmap.

Production native hardware enablement remains blocked until the unverified
items in Section 32.3 are resolved. Gate G instance binding remains outside this
document block even after Gate F is complete.
