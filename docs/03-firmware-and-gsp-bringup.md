# Firmware and GSP Bring-Up

## Part 4: Gate E

Status: implementation plan, complete for Gate E design scope

This document defines firmware handling and the first GSP-RM bring-up milestone
for the Apple Silicon macOS NVIDIA driver.

Gate E is:

> A selected, validated GSP firmware set reaches a versioned, queryable RPC
> ready state and can be shut down or quarantined without releasing memory that
> the GSP may still reference.

The milestone does not expose GPU memory allocation, FIFO channels, copy,
compute, CUDA, Vulkan, or display APIs to clients.

## 1. Preconditions

Implementation may begin when:

- Gate A and Gate B code exists and passes host and mock tests.
- Gate C and Gate D code exists and passes host and mock tests.
- The exact Turing GPU, board, enclosure, macOS, and KDK are fixed.
- BAR0 identity is hardware-verified.
- Interrupt delivery can be kept disabled and drained.
- One kernel-owned Apple IOMMU mapping can be prepared, validated, completed,
  and released while Bus Master is disabled.
- The exact GSP firmware version and matching upstream driver source snapshot
  are selected.
- Firmware redistribution and local-use terms have been reviewed.
- A recovery procedure exists for GSP timeout, GPU hang, and failed boot.

Hardware GSP execution must not begin merely because firmware parsing works on
the host.

## 2. Native Turing and GSP-RM Providers

The driver has two mutually exclusive hardware-provider modes:

```text
NativeTuringProvider
GspRmProvider
```

They may share platform, memory-descriptor, logging, and diagnostic code. They
must not share partially initialized hardware ownership.

### 2.1 `NativeTuringProvider`

Purpose:

- Provide the smallest register-visible bring-up path for Turing.
- Support later native MMU, FIFO, copy, and compute experiments where the
  required firmware and hardware paths are source-confirmed.
- Remain the default provider until Gate E passes.

It must not call GSP-RM APIs or assume GSP-created objects exist.

### 2.2 `GspRmProvider`

Purpose:

- Load and validate the selected GSP firmware set.
- Allocate and retain all firmware, WPR, queue, heap, and RPC memory.
- Start the required boot chain.
- Establish the minimal GSP-RM RPC transport.
- Query an approved read-only capability or identity response.
- Shut down cleanly or quarantine all referenced memory after failure.

It must not expose generic RM object creation to an untrusted UserClient in
Gate E.

### 2.3 Provider Selection

Provider selection is made before hardware initialization begins.

Allowed mechanisms:

- Separate signed development personalities.
- A development-only build setting.
- A documented boot argument in non-release builds.

Rules:

- Default to `NativeTuringProvider`.
- Unknown values fail closed to native mode.
- Selection is not accepted from a normal diagnostic client.
- A failed GSP startup does not automatically continue with native startup.
- Switching providers requires complete teardown and a cold device state.
- If teardown cannot prove GSP stopped, switching providers requires a full
  power cycle.

Automatic fallback is prohibited because native and GSP paths may leave
different engines, memory, interrupts, and firmware processors initialized.

## 3. Scope Boundary

Gate E includes:

- Firmware manifest parsing.
- Firmware version and digest validation.
- Trusted delivery from a signed broker to the Kext.
- Kernel-owned staging and DMA mappings.
- Generation-specific GSP boot preparation.
- Minimal interrupt or polling support required by the reviewed boot path.
- Message queue setup.
- One bounded version or identity RPC.
- Shutdown, timeout, and quarantine behavior.
- Immutable diagnostic snapshots.

Gate E excludes:

- General RM control ioctl emulation.
- User-selected firmware.
- Runtime firmware replacement.
- UVM or managed memory.
- GPU page tables for client buffers.
- FIFO channels and command submission.
- Copy and compute engine objects.
- Display/modeset firmware operations.
- Power management, suspend, or resume.
- GSP recovery through undocumented reset sequences.

## 4. Fixed Safety Boundary

- Firmware bytes are untrusted input until manifest, size, version, and digest
  validation succeeds.
- Firmware is accepted only from the project broker or an equally privileged
  signed component.
- The Kext never accepts a filesystem path from a client.
- The Kext never parses firmware directly from a user pointer.
- Every firmware blob has a fixed maximum size.
- Every offset, count, and alignment calculation is overflow-checked.
- Firmware buffers are immutable after validation.
- Bus Master remains disabled until every memory object required by the chosen
  boot step has a prepared IOMMU mapping.
- Bus Master enable is narrowly scoped to the reviewed GSP boot path.
- Firmware mappings remain prepared while GSP or a boot processor may reference
  them.
- A timeout does not release firmware, queue, heap, or RPC mappings.
- Unknown GSP messages are bounded, recorded, and rejected.
- No firmware content, signatures, keys, physical addresses, or IOVAs appear in
  normal logs or client diagnostics.
- No arbitrary GSP RPC selector is exposed to user space.
- GSP failure transitions the provider to one terminal fault state.

## 5. Gate E Success Definition

The following are individually insufficient:

- Firmware files exist.
- Firmware hashes match.
- Booter metadata parses.
- WPR layout is calculated.
- GSP reset is released.
- A status register changes.
- An interrupt occurs.
- A message queue contains bytes.

Gate E succeeds only when all of these hold:

1. The selected firmware manifest matches the target GPU and source version.
2. Every required firmware blob passes size and digest validation.
3. Every GSP-visible host buffer has a live Apple IOMMU mapping.
4. The reviewed boot sequence reaches its defined ready state within a bounded
   timeout.
5. The RPC transport validates message framing and version.
6. One approved read-only RPC completes with a structurally valid response.
7. Interrupts or polling used by the transport can be stopped and drained.
8. Bus Master is disabled after shutdown or failure containment.
9. All mappings are either safely completed and released, or explicitly held in
   quarantine because the GSP may still reference them.
10. The result is captured in a sanitized immutable diagnostic snapshot.

## 6. Firmware Trust Architecture

```text
Firmware package on disk
        |
        v
Signed arm64 broker
  - opens approved package location
  - verifies package manifest
  - verifies expected source version
  - streams bounded blobs
        |
        v
Versioned firmware UserClient method
  - fixed blob role
  - size and digest metadata
  - no path strings
        |
        v
Kext firmware validator
  - repeats structural checks
  - verifies compiled-in approved digest set
  - copies into kernel-owned immutable storage
        |
        v
GspRmProvider staging and mapping
```

The broker is not trusted to define policy. The Kext owns the approved firmware
roles, versions, maximum sizes, and digests for each supported target.

## 7. Firmware Package Model

The package contains a versioned manifest and role-addressed binary blobs.

Initial role names are placeholders until the selected upstream firmware
interface is fully audited. Expected categories include:

- GSP firmware image.
- GSP bootloader image.
- Booter load image.
- Booter unload image, if required.
- Signature or metadata sections required by the selected generation.
- Any source-confirmed FWSEC component required by the Turing path.

The manifest must include:

- Manifest size and version.
- Package identifier.
- NVIDIA driver or firmware interface version.
- Target chipset and accepted PCI device IDs.
- Role count with a strict maximum.
- Per-role type, size, alignment, and digest.
- Source repository, source release, and extraction-tool version.
- License and redistribution notice identifier.
- Reserved fields required to be zero.

The manifest must not contain runtime pointers, IOVAs, physical addresses, or
Kext object handles.

## 8. Source Baseline

Primary local references are:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/base.c`
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/tu102.c`
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/r535.c`
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/r535/`
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/rm/tu1xx.c`
- `nvidia-open/src/nvidia/src/kernel/gpu/gsp/kernel_gsp.c`
- `nvidia-open/src/nvidia/src/kernel/gpu/gsp/kernel_gsp_booter.c`
- `nvidia-open/src/nvidia/src/kernel/gpu/gsp/kernel_gsp_fwsec.c`
- `nvidia-open/src/nvidia/src/kernel/gpu/gsp/message_queue_cpu.c`
- `nvidia-open/nouveau/`

Current source commits are recorded in `docs/00-scope-and-architecture.md`.
Every later boot-sequence section must cite exact symbols from these snapshots.

## 9. Evidence Still Required

Before writing hardware boot code, the following must be resolved:

- Exact Turing chipset selected for the first GSP test.
- Exact supported firmware interface version for that chipset.
- Exact required blob set and extraction procedure.
- Exact licenses and redistribution terms for every blob.
- Exact WPR2, FRTS, heap, ELF, bootloader, and queue memory requirements.
- Which buffers must reside in VRAM versus host system memory.
- Which buffers require Apple IOMMU mappings.
- Whether the first GSP boot requires BAR1 or BAR2 access.
- Exact SEC2, FWSEC, booter, and GSP reset order.
- Required MMIO writes, masks, barriers, read-backs, and delays.
- Exact ready condition and timeout source.
- Exact message queue layout, alignment, producer/consumer ownership, and
  endianness.
- Exact minimal read-only RPC and expected response schema.
- Exact shutdown or unload RPC, if available.
- Exact behavior when GSP stops responding.
- Which reset mechanisms are safe through the Thunderbolt topology.

These are implementation blockers, not fields to fill from memory.

## 10. Firmware Interface Selection

The first research baseline is GSP-RM interface `570.144` for Turing.

Source-confirmed selection order:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/tu102.c`,
  `tu102_gsps`, lists `570.144`, then `535.113.01`, then native no-firmware.
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/tu116.c`,
  `tu116_gsps`, uses the same order for TU116/TU117.
- `nvidia-open/nouveau/extract-firmware-nouveau.py`, `whence`, marks the r535
  release deprecated and lists `570.144` as the maintained firmware set in the
  inspected snapshot.

Policy:

- `570.144` is the only initial Gate E interface.
- `535.113.01` may be added later as a separate compatibility package and code
  path.
- Firmware ABI versions are not interchangeable.
- A package must not rename one version to another.
- The extraction tool's `--revision` feature must not be used for project
  firmware packages.
- No runtime version negotiation selects an unsupported firmware set.
- The Kext rejects a validly hashed package if its interface version is not
  compiled into that Kext build.

The extraction documentation explicitly states that the GSP-RM ABI is unstable
across versions and that Nouveau requires code support for each version.

Reference:

- `nvidia-open/nouveau/extract-firmware-nouveau.txt`, "Introduction"

## 11. Turing Firmware Role Set

For the inspected Nouveau `570.144` Turing load path, required runtime roles
are:

| Role | Upstream logical name | Initial requirement |
| --- | --- | --- |
| GSP-RM | `gsp-570.144` | Required |
| GSP bootloader | `bootloader-570.144` | Required |
| Booter load | `booter_load-570.144` | Required |
| Booter unload | `booter_unload-570.144` | Required |

Source:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/tu102.c`,
  `tu102_gsp_load_rm`
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/tu102.c`,
  `tu102_gsp_load`

The NVIDIA extraction tool also emits `gen_bootloader-570.144.bin` for Turing.
No consumption of that role was found in the inspected Nouveau Turing load
function. It is therefore an optional provenance artifact, not a required Gate
E runtime role, until an exact consumer is identified.

### 11.1 Chip-Family Role Mapping

The extraction layout indicates:

- TU102, TU104, and TU106 share the TU102 GSP directory.
- TU116 and TU117 share the TU116 directory.
- TU116/TU117 use the TU102 GSP-RM and bootloader images but have separate
  booter load and unload images.
- TU10x uses signature section `.fwsignature_tu10x`.
- TU11x uses signature section `.fwsignature_tu11x`.

References:

- `nvidia-open/nouveau/extract-firmware-nouveau.py`, `whence`
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/tu102.c`, `tu102_gsp`
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/tu116.c`, `tu116_gsp`

The package must identify the exact chipset family. It may internally deduplicate
identical bytes, but the manifest retains per-role and per-family provenance.

## 12. Firmware Provenance Record

Every package build creates a machine-readable provenance record separate from
the runtime manifest.

Required fields:

- Package build timestamp.
- Extraction host tool version.
- `nvidia-open` repository URL and commit or exact release tag.
- Extraction-script path and digest.
- NVIDIA `.run` installer filename, version, source URL, and digest.
- Extracted source role and output role.
- Whether the file came from OpenRM generated source or the proprietary `.run`
  package.
- Input and output file sizes and digests.
- Symlink or shared-image relationship from the upstream layout.
- Production versus debug-fused selection.
- License or redistribution notice source.
- Person or automation identity that generated the package.

Debug-fused images are rejected for normal project hardware packages.

References:

- `nvidia-open/nouveau/extract-firmware-nouveau.txt`
- `nvidia-open/nouveau/extract-firmware-nouveau.py`
- `nvidia-open/nouveau/nouveau_firmware_layout.ods`

The provenance record is retained for review but is not trusted as runtime
policy. Runtime policy remains compiled into the Kext.

## 13. Runtime Manifest Schema

The runtime manifest uses fixed-width little-endian fields and a bounded role
array.

Conceptual schema:

```c
struct FirmwareManifestHeader {
    uint32_t size;
    uint16_t version;
    uint16_t headerSize;
    uint32_t packageId;
    uint32_t firmwareInterfaceId;
    uint16_t chipset;
    uint16_t chipFamily;
    uint32_t roleCount;
    uint32_t flags;
    uint8_t packageDigest[32];
    uint32_t reserved[8];
};

struct FirmwareRoleRecord {
    uint32_t size;
    uint16_t version;
    uint16_t role;
    uint64_t blobSizeBytes;
    uint32_t requiredAlignmentBytes;
    uint32_t flags;
    uint8_t blobDigest[32];
    uint32_t reserved[8];
};
```

This is a design shape, not a frozen ABI. Exact values are finalized only after
host parsers and all blob consumers are audited.

Validation rules:

- Reject unknown manifest versions.
- Reject duplicate roles.
- Reject missing required roles.
- Reject unknown required flags.
- Require reserved fields to be zero.
- Bound `roleCount` before multiplication.
- Check every aggregate size and offset for overflow.
- Require each blob size to match the compiled-in policy and manifest record.
- Require each digest to match both the manifest and compiled-in approved set.
- Require chipset and firmware interface to match the live Gate B identity.
- Require production-image policy.
- Reject trailing unparsed data unless the manifest version explicitly permits
  extensions.

No manifest field selects MMIO registers, addresses, timeouts, queue layouts, or
boot algorithms.

## 14. Broker Package Handling

The broker loads firmware from one project-controlled package location. It does
not accept a package path from an arbitrary CUDA, Vulkan, or diagnostic client.

Broker sequence:

1. Open the configured package without following untrusted path changes.
2. Read and validate the bounded manifest.
3. Verify package and per-role digests.
4. Verify source and interface version against broker policy.
5. Open each required role by manifest identity.
6. Create immutable memory objects for upload.
7. Establish the privileged firmware UserClient session.
8. Begin one upload transaction.
9. Send the manifest.
10. Send each role exactly once.
11. Request transaction validation.
12. Close or abort the transaction on every failure and signal.

The broker must not retain mutable writable mappings to uploaded blobs after the
transaction completes.

## 15. Firmware Upload ABI

Firmware upload is a dedicated privileged UserClient path, separate from normal
diagnostic and future compute clients.

Operation families:

```text
FIRMWARE_TRANSACTION_BEGIN
FIRMWARE_MANIFEST_SET
FIRMWARE_ROLE_SET
FIRMWARE_TRANSACTION_VALIDATE
FIRMWARE_TRANSACTION_ABORT
FIRMWARE_TRANSACTION_QUERY
```

Rules:

- One active transaction per device.
- Transaction handles include type and generation.
- The opening process must satisfy the selected entitlement or code-signing
  policy.
- Role identity is an enum, not a filename.
- Blob bytes arrive through an `IOMemoryDescriptor`, never a retained user
  pointer.
- The Kext copies bytes into kernel-owned storage before returning success.
- Each role can be set only once.
- Validation is all-or-nothing.
- Abort is idempotent.
- Client exit automatically aborts an uncommitted transaction.
- No upload operation starts hardware.

Normal compute clients never receive these selectors.

## 16. Kernel Firmware Object Model

### 16.1 `FirmwareBlob`

One immutable, validated role.

Owns:

- Role enum.
- Interface and chipset identity.
- Exact byte length.
- Kernel-owned byte storage.
- Verified digest.
- Parsed structural metadata only after a role-specific parser succeeds.
- Provenance identifier without filesystem path.

It never owns a live user memory descriptor after upload returns.

### 16.2 `FirmwareSet`

One complete validated package for one provider startup.

Owns:

- Manifest identity.
- Required `FirmwareBlob` objects.
- Optional reviewed artifacts.
- Selection policy result.
- Validation event records.

State:

```text
Empty
  -> TransactionOpen
  -> ManifestAccepted
  -> RolesCollected
  -> DigestsVerified
  -> StructuresValidated
  -> Immutable
  -> Staged
  -> InUse
  -> Released | Quarantined
```

`Immutable` is required before any DMA staging or hardware operation.

### 16.3 `FirmwarePolicy`

Compiled-in read-only policy containing:

- Supported manifest versions.
- Supported firmware interface IDs.
- Approved chipset-to-role mappings.
- Per-role minimum, maximum, and exact-size rules where known.
- Required alignment.
- Approved digests.
- Production/debug policy.
- Parser version.

Policy updates require a new signed Kext build. They cannot be supplied by a
firmware package.

## 17. Upload and Validation State Machine

```text
Idle
  -> BrokerAuthorized
  -> TransactionOpen
  -> ManifestAccepted
  -> ReceivingRoles
  -> AllRolesPresent
  -> DigestValidation
  -> StructuralValidation
  -> FirmwareReady
```

Failure from any state enters:

```text
Aborting
  -> UserDescriptorsReleased
  -> KernelCopiesZeroedOrReleased
  -> Idle
```

No Bus Master, MMIO write, interrupt enable, DMA mapping, or hardware state
change occurs in this state machine.

## 18. Structural Parsing Requirements

Digest validation proves bytes match policy; it does not prove internal offsets
are safe to consume.

Role-specific parsers must:

- Operate on bounded immutable byte spans.
- Use checked reads rather than casting unaligned user data to C structures.
- Validate magic, version, header size, data offset, data size, and alignment.
- Check every nested offset and count against the blob length.
- Reject overlap where the format requires disjoint regions.
- Validate signature count before division.
- Reject zero divisors and inconsistent signature sizes.
- Return parsed metadata with fixed-width fields.
- Remain host-testable without IOKit.

This is particularly important for the Turing booter parser. Nouveau's
`tu102_gsp_booter_ctor` consumes binary header, high-security header, patch
location, patch signature, signature count, load header, and application ranges.
The macOS implementation must validate all those accesses before creating a
Falcon firmware object.

Reference:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/tu102.c`,
  `tu102_gsp_booter_ctor`

## 19. Firmware Object Teardown

Before staging:

- Uploaded user descriptors are already released.
- Kernel copies may be freed immediately on transaction abort.

After staging but before hardware use:

- Complete any prepared DMA mapping.
- Release staging buffers in reverse order.
- Release immutable blobs after no parser or staging object references them.

After hardware use begins:

- Firmware objects follow the GSP quarantine policy defined in the later boot
  sections.
- A timeout never falls back to ordinary pre-start cleanup.

All teardown paths are idempotent and preserve the first validation or cleanup
error.

## 20. GSP Memory Address Domains

The GSP path uses multiple non-interchangeable address domains.

| Domain | Meaning | Example users |
| --- | --- | --- |
| CPU virtual address | Kext access to kernel-owned storage | Parser, metadata fill |
| Apple IOVA | PCIe address emitted by `IODMACommand` | GSP host sysmem access |
| VRAM offset | Address within NVIDIA framebuffer memory | WPR2, GSP heap, FRTS |
| GSP Radix3 address | GSP firmware virtual mapping input | Firmware ELF pages |
| BAR offset | Register offset within BAR0 | Falcon and GSP control |

Code and documentation must use explicit names such as:

- `cpuPtr`
- `iova`
- `vramOffsetBytes`
- `gspPageAddress`
- `bar0Offset`

Generic names such as `phys`, `addr`, or `base` are prohibited at boundaries
between these domains.

Nouveau's `nvkm_gsp_mem_ctor()` allocates coherent DMA memory and stores the DMA
address in `mem->addr`. That field is not evidence that a CPU physical address
is valid on macOS.

Reference:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/rm/r535/gsp.c`,
  `nvkm_gsp_mem_ctor`

The macOS replacement uses an `IOMemoryDescriptor` plus a prepared
`IODMACommand`; only the emitted IOVA is written into GSP-visible host-memory
descriptors.

## 21. Memory Categories

### 21.1 Immutable firmware source bytes

Location:

- Kernel pageable or non-pageable storage selected by the target KDK.

Use:

- Structural parsing.
- Copy source for later staging.

GPU visibility:

- None.

Lifetime:

- From successful upload validation until every staging copy and parser object
  releases it.

### 21.2 GSP-visible host sysmem

Location:

- Kernel-owned memory descriptor with a prepared Apple IOMMU mapping.

Expected examples from the inspected Nouveau path:

- WPR metadata.
- Bootloader staging image.
- Signature staging image.
- Libos initialization arguments.
- RM arguments.
- Shared command and message queues.
- Log-init, log-interrupt, and log-RM buffers.
- Radix3 level-zero and level-one tables.

GPU visibility:

- Apple IOVA only.

Lifetime:

- Role-specific. Some boot-only buffers may be released after init-done and
  post-init; queues and runtime arguments remain while GSP runs.

### 21.3 VRAM-resident regions

Location:

- Reserved offsets within usable NVIDIA framebuffer memory.

Expected Turing layout categories:

- Non-WPR heap.
- WPR2 metadata boundary.
- WPR2 heap.
- GSP firmware ELF destination.
- Boot binary destination.
- FRTS region.
- VBIOS/VGA workspace exclusion at the top of framebuffer.

GPU visibility:

- Native VRAM offsets, not Apple IOVAs.

Lifetime:

- Reserved before GSP boot and retained until GSP shutdown is proven or the
  provider is quarantined.

### 21.4 CPU-only diagnostic copies

Location:

- Kernel-owned bounded buffers not visible to GSP.

Use:

- Sanitized copies of firmware parser diagnostics.
- Sanitized copies of GSP log data after hardware shutdown is proven.

These copies must not preserve firmware contents or privileged addresses in the
normal client ABI.

## 22. `GspHostMemory` Abstraction

`GspHostMemory` replaces Linux coherent-DMA allocation for GSP-visible sysmem.

Owns:

- One kernel memory descriptor.
- One `IODMACommand`.
- One prepared range.
- A bounded IOVA segment list.
- CPU mapping when required.
- Direction and synchronization state.
- GSP-role and lifetime category.

Required invariants:

- The descriptor is allocated before command creation.
- `prepare()` succeeds before any IOVA is published into metadata.
- The complete role range is represented by validated segments.
- The object cannot be resized while prepared.
- The IOVA list remains kernel-private.
- The object is retained by every metadata or queue object containing its IOVA.
- `complete()` occurs only after GSP can no longer reference the object.
- Cleanup is idempotent.

The abstraction must support two explicit mapping shapes:

- Single contiguous IOVA range.
- Multiple IOVA segments represented through a source-confirmed GSP page-table
  format.

It must not silently pretend a scatter/gather list is contiguous.

## 23. Contiguity and GSP Page-Size Constraint

The inspected Nouveau r535/r570 common code documents important constraints:

- GSP understands 4 KiB pages for the libos logging page arrays.
- `LOGINIT`, `LOGINTR`, and `LOGRM` are currently expected to be physically
  contiguous by GSP-RM in that path.
- `create_pte_array()` derives one entry per 4 KiB page from one contiguous DMA
  base address.

Reference:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/rm/r535/gsp.c`,
  `create_pte_array`
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/rm/r535/gsp.c`,
  `r535_gsp_libos_init`

Consequences for macOS:

- A multi-segment Apple IOMMU mapping is not automatically valid for these
  buffers.
- Gate E must either obtain one contiguous IOVA range satisfying the role, or
  prove that the selected 570 interface accepts a page list with non-contiguous
  IOVAs for that exact field.
- CPU physical contiguity is not the requirement; the GSP-visible address shape
  is the relevant property.
- The 16 KiB Apple CPU page size cannot be written directly into a GSP format
  that expects 4 KiB entries without an explicitly validated subpage mapping
  design.

Until that design is proven, each role requiring contiguous 4 KiB GSP pages is
an explicit Gate E blocker.

## 24. Host Memory Role Table

This table is provisional until the 570-specific consumers are fully audited.

| Role | Initial size evidence | Mapping shape | Lifetime |
| --- | --- | --- | --- |
| WPR metadata | `sizeof(GspFwWprMeta)` | Contiguous IOVA required initially | Through boot |
| Boot firmware staging | Parsed bootloader data size | Contiguous IOVA required initially | Through post-init |
| Signature staging | ELF signature section size | Audit required | Through boot |
| Libos args | `0x1000` in common r535 path | Contiguous IOVA | Through init-done |
| LOGINIT | `0x10000` | Contiguous IOVA with 4 KiB entries | Runtime or retained copy |
| LOGINTR | `0x10000` | Contiguous IOVA with 4 KiB entries | Runtime or retained copy |
| LOGRM | `0x10000` | Contiguous IOVA with 4 KiB entries | Runtime or retained copy |
| RMARGS | At least one page; interface-specific | Contiguous IOVA initially | Runtime |
| Shared queue memory | Interface-specific | Contiguous or page-table-backed after audit | Runtime |
| Radix3 level 0/1 | `GSP_PAGE_SIZE` each in common path | Contiguous IOVA | Through firmware use |

Sizes copied from r535 common code are not frozen for 570 until the selected
570 implementation and structures are verified.

## 25. VRAM Availability Prerequisite

Turing GSP WPR2 is placed in VRAM near the top of usable framebuffer memory.
The inspected `tu102_gsp_oneinit()` calls `nvkm_fb_vidmem_size()` and derives a
layout below the VBIOS/VGA workspace.

Reference:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/tu102.c`,
  `tu102_gsp_oneinit`

Gate E therefore depends on a minimal, separately planned VRAM discovery and
reservation mechanism even though general client VRAM allocation is Gate F.

The Gate E VRAM component is limited to:

- Read and validate usable framebuffer size.
- Identify top-of-VRAM exclusions required by the selected Turing source path.
- Reserve one immutable GSP-only range.
- Prevent any other project component from allocating that range.
- Provide checked VRAM-offset arithmetic.
- Release the reservation only after GSP shutdown is proven or after a full
  device power cycle.

It does not expose VRAM allocation to clients.

## 26. Turing WPR2 Layout

The inspected Nouveau Turing path derives regions downward from the top of
usable framebuffer memory:

```text
high VRAM
  VBIOS/VGA workspace exclusion
  FRTS
  boot binary
  GSP firmware ELF
  WPR2 heap
  WPR metadata-aligned WPR2 start
  non-WPR heap
low VRAM
```

Source-confirmed alignments in the inspected path include:

- FRTS top aligned down to `0x20000`.
- Boot region start aligned down to `0x1000`.
- ELF region start aligned down to `0x10000`.
- WPR2 heap start aligned down to `0x100000`.
- WPR2 start aligned down to `0x100000`.
- WPR end aligned down to `0x20000`.

Reference:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/tu102.c`,
  `tu102_gsp_oneinit`

These constants may be implemented only for the matching selected firmware and
chipset path. They are not generic allocator defaults.

## 27. WPR Layout Validation

The layout calculator is a host-testable pure function. It accepts explicit
sizes and returns typed VRAM offsets.

Every subtraction follows this pattern:

1. Validate the lower operand is not greater than the upper boundary.
2. Perform checked subtraction.
3. Align down using a validated power-of-two alignment.
4. Confirm alignment did not move below the reserved lower bound.
5. Confirm the resulting range does not overlap the next region.

Required validations:

- Framebuffer size is source- or hardware-confirmed.
- VBIOS/VGA workspace range is within framebuffer size.
- FRTS size is correct for the selected chipset.
- Boot and ELF sizes match validated firmware structures.
- Heap-size calculation does not overflow.
- WPR2 start is below WPR2 end.
- Non-WPR heap is below WPR2 and above the reserved lower limit.
- No range overlaps an MMU-locked or board-reserved region.
- Every offset and size fits the field width consumed by GSP metadata.
- No CPU pointer or Apple IOVA is passed into the VRAM layout calculator.

The calculator must reject zero or implausible framebuffer sizes. It must not
wrap an underflow into a large VRAM offset.

## 28. WPR Heap Sizing

`tu102_gsp_wpr_heap_size()` derives heap size from:

- Firmware-interface OS carveout size.
- Firmware-interface base size.
- A per-GiB framebuffer term aligned to 1 MiB.
- A client-allocation term aligned to 1 MiB.
- A firmware-interface minimum heap size.

Reference:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/tu102.c`,
  `tu102_gsp_wpr_heap_size`
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/rm/r570/rm.c`

The project must import the selected 570 constants with provenance and unit
tests. It must not use constants from r535 merely because the structure names
match.

## 29. WPR Metadata Construction

`GspFwWprMeta` combines host-memory IOVAs and VRAM offsets. The implementation
must assign them through distinct typed setters.

Host-memory fields include, in the inspected path:

- Radix3 level-zero IOVA.
- Bootloader staging IOVA.
- Signature staging IOVA.

VRAM fields include:

- Non-WPR heap offset and size.
- WPR2 start and end.
- WPR2 heap offset and size.
- Firmware ELF offset.
- Boot binary offset.
- FRTS offset and size.
- VGA workspace offset and size.

Reference:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/tu102.c`,
  `tu102_gsp_wpr_meta_init`

Metadata construction occurs only after:

- All referenced host mappings are prepared and retained.
- The WPR layout passes full validation.
- Firmware structures and sizes are validated.
- The metadata object itself has a prepared mapping.

The object becomes immutable before its IOVA is placed in the booter mailbox.

## 30. Staging State Machine

```text
FirmwareReady
  -> HostObjectsAllocated
  -> HostMappingsPrepared
  -> MappingShapesValidated
  -> VramSizeKnown
  -> VramExclusionsKnown
  -> WprLayoutCalculated
  -> WprRangeReserved
  -> FirmwareSectionsParsed
  -> Radix3Built
  -> WprMetadataBuilt
  -> StagingReady
```

No hardware boot write occurs before `StagingReady`.

Failure before `StagingReady`:

- Bus Master remains disabled.
- Complete prepared host mappings in reverse order.
- Release host objects.
- Release the WPR reservation because no processor was allowed to reference it.
- Release immutable firmware objects after parser references are gone.

Failure after hardware boot begins uses the quarantine rules in the next plan
section and must not return to ordinary staging cleanup.

## 31. Bus Master Entry Condition for GSP

Gate E is the first phase allowed to request a narrowly scoped Bus Master enable
for GSP boot, but only after all of these hold:

- Gate C and Gate D are hardware-verified.
- `GspRmProvider` is selected before initialization.
- `FirmwareSet` is immutable.
- Every GSP-visible host object has a prepared mapping.
- Every mapping shape matches its role's source-confirmed requirement.
- WPR2 layout is validated and reserved.
- WPR metadata references only live IOVAs and valid VRAM offsets.
- Required interrupt delivery is configured but hardware sources remain in the
  approved pre-boot state.
- The exact next hardware action and rollback behavior are documented.
- Shutdown can quarantine every referenced object.

The GSP provider owns a private scoped Bus Master operation. General platform or
diagnostic interfaces still do not expose a public enable setter.

Immediately after enabling, the provider must read back the command bit. If the
bit cannot be verified, no hardware boot write is issued and staging is
unwound with mappings still retained until Bus Master is confirmed disabled.

## 32. Cache and Synchronization Policy

Until Apple Silicon coherency is hardware-confirmed for each role:

- Synchronize CPU-written metadata, firmware staging, page tables, arguments,
  and command queues before GSP access.
- Synchronize GSP-written message queues and log buffers before CPU parsing.
- Do not synchronize or complete a mapping from interrupt context.
- Keep producer and consumer indices in explicitly ordered memory operations.
- Treat MMIO doorbells and queue memory as different ordering domains.
- Document the barrier before each boot mailbox or doorbell write.

The exact `IODMACommand::synchronize()` directions and memory-order primitives
must be validated against the selected KDK. Linux coherent allocation behavior
is not evidence that synchronization is unnecessary on macOS.

## 33. Required Pre-Boot Providers

GSP boot is not an isolated BAR0 operation. The selected Turing path requires a
small set of reviewed internal providers.

### 33.1 `MinimalVbiosProvider`

Responsibilities:

- Obtain the board VBIOS through a source-confirmed path.
- Parse only the PMU/FWSEC descriptors required by Gate E.
- Validate every pointer, table version, header length, and image range.
- Provide immutable descriptor objects to the FWSEC builder.

It must not expose the VBIOS image to clients or implement display parsing.

FWSEC source dependency:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/fwsec.c`,
  `nvkm_gsp_fwsec_init`

The source path searches VBIOS PMU entries for type `0x85` and supports
descriptor versions 2 and 3. These details remain inside the reviewed parser.

### 33.2 `Sec2FalconProvider`

Responsibilities:

- Construct the Turing SEC2 Falcon register view.
- Provide bounded PIO access required by booter load and unload.
- Implement only source-confirmed reset, load, boot, mailbox, and halt checks.
- Keep SEC2 interrupt delivery masked unless the selected path proves it is
  required.

References:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/engine/sec2/tu102.c`
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/falcon/gm200.c`
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/falcon/gp102.c`

This provider is not a general SEC2 command API.

### 33.3 `GspFalconProvider`

Responsibilities:

- Provide checked access to the GSP Falcon register aperture.
- Implement reset into the reviewed RISC-V state.
- Install boot arguments and application version at planned lifecycle points.
- Check RISC-V active state.
- Prevent access after BAR0 detach.

Reference:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/tu102.c`,
  `tu102_gsp_flcn`

### 33.4 `GspFramebufferProvider`

Responsibilities:

- Determine usable VRAM size.
- Identify and reserve the Gate E WPR2 range.
- Provide checked VRAM-offset calculations.
- Prevent overlap with VBIOS/VGA workspace and confirmed board reservations.

It does not allocate client VRAM or expose a BAR1 mapping.

### 33.5 `GspQueueProvider`

Responsibilities:

- Allocate and map shared queue memory.
- Build validated 4 KiB GSP page entries.
- Initialize queue headers and offsets.
- Provide ordered producer and consumer index access.
- Bound message and continuation sizes.

References:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/rm/r535/gsp.c`,
  `r535_gsp_shared_init`
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/rm/r535/rpc.c`

## 34. Dependency Gate Before Hardware Writes

The GSP hardware sequence is blocked until this state is reached:

```text
FirmwareSet immutable
VBIOS FWSEC descriptors validated
SEC2 Falcon provider ready
GSP Falcon provider ready
Usable VRAM size known
WPR2 range reserved
All host mappings prepared
Radix3 validated
Shared queues validated
RMARGS and system-info fields validated
Interrupt delivery disabled or in approved pre-boot state
Bus Master disabled
```

Nouveau's generic layout constructs GSP before several subdevices, but
`tu102_gsp_oneinit()` consumes FB, SEC2, VBIOS, and Falcon services. The project
models actual consumption dependencies rather than treating constructor order
as proof of readiness.

References:

- `linux-nouveau/drivers/gpu/drm/nouveau/include/nvkm/core/layout.h`
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/tu102.c`,
  `tu102_gsp_oneinit`

## 35. Firmware Image and Radix3 Preparation

The selected common one-init path performs:

1. Parse `.fwimage` from the GSP-RM ELF.
2. Create DMA-visible firmware image backing.
3. Parse the chipset-specific signature section.
4. Allocate signature staging aligned to the source requirement.
5. Build the three-level Radix3 page table.
6. Register bounded initialization message handlers.
7. Parse and stage the GSP bootloader.
8. Initialize libos arguments, logging buffers, queues, and RMARGS.
9. Populate system-information and registry records.

Reference:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/rm/r535/gsp.c`,
  `r535_gsp_oneinit`

Although common implementation is shared with r535 code, every selected
structure must use the r570 headers and exact field layout.

### 35.1 ELF Parsing

The host parser validates:

- ELF magic, class, data encoding, and expected machine format.
- Section-table offset, count, and entry size.
- String-table index and range.
- Every section-name offset.
- Every selected section offset and size.
- Required `.fwimage` uniqueness.
- Required signature-section uniqueness.
- No arithmetic overflow or out-of-blob access.

Do not reproduce `r535_gsp_elf_section()` as unchecked pointer casts.

### 35.2 Radix3 Format

The inspected path describes:

- One 4 KiB level-zero page pointing to level one.
- One 4 KiB level-one page with up to 512 level-two page pointers.
- Level-two entries pointing to 4 KiB firmware-image pages.
- A maximum represented firmware size of 1 GiB.

Reference:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/rm/r535/gsp.c`,
  `nvkm_gsp_radix3_sg`

The macOS builder writes Apple IOVAs into every table entry and validates page
count, capacity, alignment, complete coverage, mapping generation, and cache
synchronization.

Apple 16 KiB pages may contribute four 4 KiB entries only if the prepared IOVA
mapping proves the required subpage continuity. Otherwise Gate E is blocked.

## 36. Shared Queue Preparation

The inspected common path allocates one object containing:

- A page-entry array.
- A `0x40000` command queue.
- A `0x40000` status/message queue.

It uses 4 KiB message slots and one 4 KiB page entry per shared-memory page.

Reference:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/rm/r535/gsp.c`,
  `r535_gsp_shared_init`

The r570 sizes and header layouts must be confirmed before implementation.

Validation requires:

- Overflow-safe total size and page-entry count.
- Aligned, non-overlapping queue ranges.
- Header page excluded from normal entries.
- Non-zero message count within field width.
- Producer and consumer pointers inside validated headers.
- Selected interface message size.
- A valid GSP-visible address shape for the complete object.

## 37. R570 System Information Adaptation

The Linux r570 `GspSystemInfo` population cannot be copied mechanically.

References:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/rm/r570/gsp.c`,
  `r570_gsp_set_system_info`
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/rm/r570/nvrm/gsp.h`,
  `GspSystemInfo`

Source-confirmed macOS candidates include PCI IDs, revision, BDF identity, and
assigned BAR resource addresses after their exact field semantics are verified.

Candidates for explicit zero or false, after firmware acceptance is confirmed:

- ACPI method data, matching the source's non-x86 behavior.
- Primary-display flag.
- Preserve-video-memory flag during cold bring-up.

Blocking fields include:

- `maxUserVa`, because Linux `TASK_SIZE` is not a macOS GPU-VA policy.
- PCI configuration mirror base and size.
- BAR1 and BAR2 meanings before those apertures are audited.
- Unknown platform, IOMMU, coherency, NUMA, or OS capability fields.

Gate E cannot boot until every required field has one reviewed macOS value.
Unknown fields must not be populated with Linux values or arbitrary zeros.

## 38. Hardware Boot State Machine

```text
StagingReady
  -> BusMasterEnablePending
  -> BusMasterEnabled
  -> FwsecFrtsPrepared
  -> FwsecFrtsCompleted
  -> GspResetToRiscv
  -> LibosArgumentInstalled
  -> BooterLoadPrepared
  -> BooterLoadCompleted
  -> GspRiscvActive
  -> InitDoneWaiting
  -> InitDoneReceived
  -> StaticInfoReceived
  -> GspReady
```

Every transition records:

- Stable event ID.
- Previous and next state.
- Source-sequence identifier.
- Bounded deadline identifier when a wait occurs.
- Whether GSP-visible memory became live at that transition.

After `BusMasterEnabled`, ordinary staging cleanup is no longer allowed.

## 39. Turing Boot Sequence

This sequence is tied to the inspected Turing and r570 source. Exact MMIO helper
implementations require a separate provenance table for every offset, mask,
barrier, read-back, and timeout.

### 39.1 Enable Bus Master

Before enable:

- Synchronize every CPU-written GSP host object for device access.
- Verify all referenced mappings remain prepared.
- Verify WPR2 reservation and metadata generation are current.
- Verify interrupt delivery is disabled or in the approved pre-boot state.

Enable Bus Master through the private GSP provider operation and read back the
PCI command bit.

On failure:

- Issue no Falcon or GSP boot write.
- Disable Bus Master if it changed.
- Return to pre-boot cleanup only after the bit is verified clear.

### 39.2 Prepare SEC2 booter objects

Construct booter-load and booter-unload objects from validated role images,
signature metadata, and the SEC2 Falcon provider.

Reference:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/tu102.c`,
  `tu102_gsp_booter_ctor`

Pure parsing and allocation should complete before Bus Master enable. Any
device-visible mapping remains retained after hardware execution begins.

### 39.3 Run FWSEC-FRTS

The inspected Turing path reserves a 1 MiB FRTS region and patches its VRAM page
offset and page count into the FWSEC command.

References:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/tu102.c`,
  `tu102_gsp_oneinit`
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/fwsec.c`,
  `nvkm_gsp_fwsec_frts`

The implementation must:

1. Build FWSEC only from validated VBIOS descriptors.
2. Validate every IMEM, DMEM, interface, and signature range.
3. Patch only the reviewed FRTS command fields.
4. Synchronize the firmware image for device access.
5. Boot through the approved Falcon path.
6. Verify the source-defined error field.
7. Read and validate WPR2 state registers.

Unknown result values fail the boot and enter quarantine.

### 39.4 Reset GSP into RISC-V mode

Execute the selected Turing GSP reset function and require its memory-scrubbing
wait to complete. Then write the libos argument IOVA into the source-defined GSP
Falcon register pair.

Reference:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/tu102.c`,
  `tu102_gsp_oneinit`
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/falcon/gp102.c`,
  `gp102_flcn_reset_eng`
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/falcon/gm200.c`,
  `gm200_flcn_reset_wait_mem_scrubbing`

The libos mapping remains prepared through init-done and post-init.

### 39.5 Execute booter-load

Place the immutable WPR metadata IOVA in the SEC2 booter mailbox and execute the
booter-load firmware.

References:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/tu102.c`,
  `tu102_gsp_init`
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/tu102.c`,
  `tu102_gsp_booter_load`

The generic Falcon boot path:

- Acquires Falcon ownership.
- Patches the selected production signature.
- Resets and sets up the Falcon.
- Synchronizes firmware memory for device access.
- Loads IMEM/DMEM or bootloader data.
- Starts the Falcon.
- Waits for the source-defined halt state.
- Checks mailbox results.

References:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/falcon/fw.c`,
  `nvkm_falcon_fw_boot`
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/falcon/gm200.c`,
  `gm200_flcn_fw_boot`

### 39.6 Verify GSP RISC-V active

Write the validated boot application version at the source-defined point and
require the GSP Falcon RISC-V active check to pass.

Reference:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/rm/r535/gsp.c`,
  `r535_gsp_init`

Failure enters quarantine because GSP execution may already have started.

### 39.7 Wait for GSP init-done

Poll the validated status queue for `NV_VGPU_MSG_EVENT_GSP_INIT_DONE`.

Before advancing a queue read pointer, validate:

- Queue producer and consumer indices are in range.
- Element count is non-zero and bounded.
- Message header fits the queue element.
- Checksum matches the selected interface algorithm.
- RPC header version and signature match.
- Message and RPC lengths are bounded.
- Continuation count and aggregate size are bounded.
- Function ID is expected or has a registered bounded handler.
- RPC result fields indicate success.
- Sequence policy matches the request or event type.

References:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/rm/r535/gsp.c`,
  `r535_gsp_init`
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/rm/r535/rpc.c`,
  `r535_gsp_msg_recv`

Unknown initialization events are recorded with function ID and bounded length,
but their payload is not exposed to normal clients.

### 39.8 Execute minimal post-init query

Run the selected r570 static-info query and validate the full response before
copying an approved subset into the internal GSP snapshot.

Reference:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/rm/r570/gsp.c`,
  `r570_gsp_get_static_info`

Gate E does not create general RM clients or engine objects. Internal handles
returned in static info remain private and unused until later plans.

### 39.9 Establish `GspReady`

Only after init-done and static-info succeed:

- Mark GSP running.
- Freeze the successful boot diagnostic snapshot.
- Enable only the approved GSP runtime message path.
- Release only buffers proven by source to be boot-only.
- Retain runtime queues, RMARGS, logging buffers, Radix3, firmware backing, WPR2
  reservation, and every object still referenced by GSP.

The inspected Nouveau post-init releases boot firmware and libos argument memory
after its post-init work. The project may do the same only after confirming the
selected r570 path and asynchronous lifetime.

Reference:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/rm/r535/gsp.c`,
  `r535_gsp_postinit`

## 40. RPC Transport Rules

The RPC implementation is an internal transport, not an RM ioctl passthrough.

Required properties:

- Fixed maximum element and aggregate message sizes.
- Bounded continuation records.
- Checked checksum and header fields.
- Monotonic request sequence with explicit wrap policy.
- One command-queue lock and one message-queue lock with documented order.
- No blocking wait while holding a lock required by interrupt completion.
- CPU-to-GSP synchronization before publishing command write pointer.
- GSP-to-CPU synchronization before reading status data.
- Ordered write-pointer update before MMIO doorbell.
- Ordered read-pointer update after message consumption.
- Unknown notifications cannot allocate unbounded memory.
- Fatal transport corruption produces one GSP-lost transition.

The inspected source uses 4 KiB minimum messages and 16-page maximum message
elements. Those constants require r570 confirmation before implementation.

Reference:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/rm/r535/rpc.c`

## 41. Timeout Policy

Upstream source contains several timeout and retry budgets:

- Falcon memory-scrubbing and bind waits use bounded millisecond waits.
- Generic Falcon boot waits up to 2000 ms for halt in the inspected path.
- GSP shutdown waits up to 2000 ms for a mailbox state.
- Message receive starts with 4,000,000 short sleep retries.
- CPU sequencer register-poll commands may provide a timeout and otherwise use
  a 4,000,000 microsecond default.

References:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/falcon/gm200.c`
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/rm/r535/gsp.c`
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/rm/r535/rpc.c`

Do not translate retry counts directly into exact wall-clock guarantees.
`usleep_range(1, 2)` is scheduler-dependent. macOS waits use named monotonic
deadlines and record elapsed time.

Every timeout requires:

- Source reference.
- Operation name.
- Initial rationale.
- Target-hardware measurement.
- Defined timeout state transition.
- Quarantine consequences.

No Gate E wait is unbounded.

## 42. Boot Failure Boundary

Failure handling depends on the highest reached state.

Before `BusMasterEnabled`:

- Use ordinary staging cleanup.

After `BusMasterEnabled` but before Falcon start:

- Disable Bus Master, verify it is clear, then unwind staging.

After FWSEC, SEC2 booter, or GSP execution begins:

- Disable new operations and client access.
- Disable OS interrupt delivery when safe.
- Attempt only the source-confirmed stop step valid for the reached state.
- Disable Bus Master only after the relevant processor is proven halted or the
  device is otherwise contained.
- Keep every potentially referenced mapping prepared.
- Keep WPR2 reserved.
- Enter `GspQuarantined` if stop cannot be proven.

A timeout, malformed message, or invalid mailbox result never returns to
ordinary mapping cleanup.

## 43. Quarantine State

`GspQuarantined` is a terminal state for the current device attachment.

In quarantine:

- No new UserClient opens are accepted.
- No RPC is sent except an already approved shutdown attempt.
- No provider fallback occurs.
- No firmware, queue, log, Radix3, WPR metadata, or WPR2 reservation that may be
  referenced by hardware is released.
- Bus Master state is recorded and changed only through the approved containment
  sequence.
- Interrupt delivery is disabled and drained where possible.
- The first fatal record and a bounded log snapshot are frozen.
- Recovery requires a proven reset, Kext unload with hardware containment, or a
  full power cycle.

Quarantine may intentionally retain memory. That is safer than allowing DMA to
freed memory.

## 44. Normal GSP Shutdown State Machine

Normal cold shutdown uses:

```text
GspReady
  -> GspStopping
  -> NewRpcBlocked
  -> RuntimeInterruptsDisabled
  -> UnloadRpcSent
  -> GspUnloadAcknowledged
  -> GspFalconReset
  -> FwsecSbCompleted
  -> BooterUnloadCompleted
  -> GspProcessorsStopped
  -> BusMasterDisabled
  -> RuntimeMappingsCompleted
  -> WprReservationReleased
  -> GspStopped
```

Each transition requires the previous postcondition. A failed transition does
not skip ahead to memory release.

## 45. Shutdown Sequence

### 45.1 Block new activity

- Reject new clients and diagnostics that could send RPC.
- Reject new internal object creation.
- Mark all future queue producers offline.
- Wait only for bounded in-flight Gate E diagnostics.

Gate E has no client compute submissions to drain.

### 45.2 Disable runtime interrupt processing

Disable and drain the approved GSP runtime interrupt source before releasing
queue or BAR0 resources. Preserve polling capability needed by the reviewed
shutdown sequence if source-confirmed.

The implementation must distinguish:

- OS interrupt delivery disabled.
- GSP hardware source masked.
- Queue polling still permitted.

### 45.3 Send unloading RPC

Send `NV_VGPU_MSG_FUNCTION_UNLOADING_GUEST_DRIVER` with cold-shutdown fields
matching the selected interface.

Reference:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/rm/r535/gsp.c`,
  `r535_gsp_rpc_unloading_guest_driver`

The request and reply are validated like all other RPCs. Failure enters
quarantine unless a later source-confirmed stop step is valid without the RPC.

### 45.4 Wait for unload acknowledgement

The inspected path waits for GSP Falcon mailbox register `0x040` to reach
`0x80000000` with a bounded 2000 ms source wait.

Reference:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/rm/r535/gsp.c`,
  `r535_gsp_fini`

The project must treat timeout as failure. It must not set `running = false`
solely because the deadline expired.

### 45.5 Reset GSP Falcon

After unload acknowledgement, execute the source-confirmed GSP Falcon reset and
verify the resulting state.

Reference:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/tu102.c`,
  `tu102_gsp_fini`

### 45.6 Execute FWSEC-SB

Run the secure-boot cleanup command built from the validated VBIOS descriptor.
Verify its source-defined error field is zero.

Reference:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/fwsec.c`,
  `nvkm_gsp_fwsec_sb`

### 45.7 Execute booter-unload

Run the validated SEC2 booter-unload image. For cold shutdown, the inspected
path uses mailbox values initialized to `0xff` and verifies that WPR2 is no
longer set.

Reference:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/tu102.c`,
  `tu102_gsp_booter_unload`
- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/tu102.c`,
  `tu102_gsp_fini`

The exact mailbox values and WPR2 verification registers require entry in the
register provenance table before implementation.

### 45.8 Disable Bus Master

Only after GSP, SEC2, FWSEC, and booter paths are proven stopped:

1. Disable Bus Master.
2. Read back the PCI command bit.
3. Prevent all future device-visible mapping use.

If Bus Master cannot be verified disabled, do not complete any mapping.

### 45.9 Release runtime resources

After processor stop and Bus Master disable are proven:

1. Synchronize and copy bounded diagnostic log data if requested.
2. Complete queue, RMARGS, log, metadata, signature, Radix3, and firmware
   mappings in reverse ownership order.
3. Clear memory descriptors.
4. Release CPU mappings and buffers.
5. Release immutable firmware objects.
6. Release WPR2 and non-WPR reservations.
7. Continue Gate C/B teardown.

## 46. Shutdown Error Policy

The inspected Nouveau Turing fini path warns on some failures and continues.
The project must not silently swallow those failures.

Rules:

- Preserve the first shutdown error.
- Continue only when the next operation is source-confirmed as safe from the
  actual reached state.
- Do not mark GSP stopped if unload acknowledgement failed.
- Do not execute booter-unload if its prerequisites are unknown.
- Do not disable Bus Master if a processor may still need access to complete an
  approved stop operation.
- Do not release mappings or WPR2 on uncertain stop.
- Enter quarantine on any unresolved hardware-state failure.

## 47. Suspend and Resume

Suspend, runtime power management, hibernate, and resume are not supported by
Gate E.

The inspected source contains suspend/resume metadata, FBSR storage, Radix3,
and a Turing-specific delay. Those paths require a separate plan.

Reference:

- `linux-nouveau/drivers/gpu/drm/nouveau/nvkm/subdev/gsp/rm/r535/gsp.c`,
  `r535_gsp_fini`

For Gate E:

- A sleep request transitions the device offline before sleep when possible.
- The driver does not claim GSP state survives sleep.
- Resume requires a cold provider initialization or a full power cycle.

## 48. Diagnostic ABI

Gate E adds privileged upload operations from Sections 14-15 and read-only GSP
diagnostic operations:

```text
QUERY_FIRMWARE_POLICY
QUERY_FIRMWARE_TRANSACTION
RUN_GSP_STAGING_VALIDATION
RUN_GSP_BOOT_TEST
QUERY_GSP_RESULT
RUN_GSP_SHUTDOWN_TEST
```

Restrictions:

- Only the signed firmware broker can upload packages.
- Only one boot or shutdown test may run per device.
- No selector accepts an MMIO offset, RPC function ID, mailbox value, IOVA, or
  VRAM offset.
- The Kext selects the compiled-in firmware interface and boot sequence.
- Boot tests require an explicit development entitlement and destructive-test
  flag.
- Read-only clients receive immutable sanitized snapshots.

Snapshots include:

- Firmware package and interface IDs.
- Chipset and provider mode.
- Validated role-presence flags and sizes.
- Staging-state and mapping-shape results.
- WPR layout sizes without offsets.
- Boot and shutdown state.
- RPC function category for approved queries.
- Timeout identifier and elapsed duration.
- Quarantine state and retained-resource counts.
- Stable event IDs.

They exclude firmware bytes, hashes usable as package contents, raw GSP logs,
internal RM handles, BAR addresses, IOVAs, and VRAM offsets.

## 49. Stable Event IDs

| Range | Category |
| --- | --- |
| `0x0d00-0x0dff` | Firmware package and manifest validation |
| `0x0e00-0x0eff` | Firmware role upload and immutable objects |
| `0x0f00-0x0fff` | GSP host-memory and Radix3 staging |
| `0x1000-0x10ff` | WPR layout and reservation |
| `0x1100-0x11ff` | FWSEC, SEC2, and booter execution |
| `0x1200-0x12ff` | GSP init and RPC transport |
| `0x1300-0x13ff` | GSP shutdown and quarantine |

Required named events include firmware rejected, role missing, digest mismatch,
ELF invalid, mapping shape rejected, WPR underflow, Bus Master enabled, FWSEC
failed, booter mailbox mismatch, RISC-V inactive, init-done timeout, RPC invalid,
static-info accepted, unload timeout, booter-unload failed, Bus Master disabled,
and quarantine entered.

## 50. Required Host Tests

### 50.1 Firmware manifest tests

`tests/host/FirmwareManifestTests.cpp` covers:

- Supported and unsupported versions.
- Missing, duplicate, and unknown roles.
- Size and count overflow.
- Non-zero reserved fields.
- Chipset and interface mismatch.
- Digest mismatch.
- 535/570 cross-version rejection.

### 50.2 Firmware parser tests

`tests/host/GspFirmwareParserTests.cpp` covers:

- Valid and malformed ELF headers and section tables.
- Missing or duplicate `.fwimage` and signature sections.
- Truncated booter and bootloader headers.
- Signature count zero and size inconsistency.
- FWSEC v2/v3 descriptor bounds.
- Every nested offset near integer and blob boundaries.

### 50.3 Radix3 tests

`tests/host/GspRadix3Tests.cpp` covers:

- Zero, one-page, multi-page, and maximum-policy firmware sizes.
- Level capacity boundaries.
- 4 KiB alignment.
- Multi-segment IOVA input.
- 16 KiB host-page subpage continuity accepted and rejected cases.
- Complete page coverage and stale mapping generation.

### 50.4 WPR layout tests

`tests/host/GspWprLayoutTests.cpp` covers:

- TU10x/TU11x valid layouts.
- Every alignment boundary.
- Framebuffer-size and subtraction underflow.
- Oversized firmware and heap.
- Workspace and reserved-range overlap.
- Field-width overflow.
- r535 constants rejected from r570 policy.

### 50.5 Queue and RPC tests

`tests/host/GspRpcTests.cpp` covers:

- Queue layout and pointer bounds.
- Header, checksum, length, and sequence validation.
- Continuation assembly and limits.
- Unknown event suppression.
- RPC result mapping.
- Producer/consumer wrap.
- Timeout and cancellation state.

## 51. Required Mock Tests

`tests/mock/GspStartupCleanupTests.cpp` injects failure after every staging and
boot transition.

It verifies:

- No Bus Master enable before `StagingReady`.
- Reverse cleanup before hardware start.
- Quarantine after FWSEC, SEC2, or GSP start uncertainty.
- No mapping completion while hardware may reference it.
- WPR reservation retention in quarantine.
- Shutdown progression only when prerequisites hold.
- First error preservation.
- Repeated shutdown and provider termination idempotence.

`tests/mock/FirmwareUploadTests.cpp` verifies authorization, transaction handles,
client exit abort, user-descriptor release, immutable kernel copies, and no
hardware side effects during upload.

## 52. Hardware Tools

### 52.1 `gpu-firmware-validate`

Runs package upload and structural validation without staging or hardware use.

Required output:

- Package/interface ID.
- Target chipset.
- Required role presence and sizes.
- Digest and structural validation result.
- Provenance record identifier.
- No firmware contents.

### 52.2 `gpu-gsp-stage-test`

Runs host mapping, mapping-shape, Radix3, WPR calculation, and reservation tests
with Bus Master disabled.

It must release all resources after success because no processor was started.

### 52.3 `gpu-gsp-boot-test`

Runs one bounded Gate E boot and read-only RPC query.

Required options:

```text
--firmware-package <approved-package-id>
--timeout-profile <reviewed-profile>
--json <output-path>
--seed <value>
--i-understand-gsp-may-hang
```

Required output:

- Source/Kext/ABI/firmware versions.
- Device identity.
- State-transition event IDs and elapsed durations.
- Init-done and static-info validation result.
- Bus Master final state.
- Shutdown result or quarantine state.
- Retained-resource counts without addresses.

### 52.4 `gpu-gsp-shutdown-test`

Runs only after a successful boot in the same controlled session. It verifies
unload RPC, mailbox acknowledgement, GSP reset, FWSEC-SB, booter-unload, Bus
Master disable, mapping completion, and WPR release.

No tool automatically retries a failed boot or shutdown.

## 53. Hardware Test Order

1. Validate package offline and with the Kext upload parser.
2. Run staging with Bus Master disabled.
3. Power-cycle and verify Gate B/C/D again.
4. Run one GSP boot with the shortest reviewed timeout profile.
5. On success, run one static-info query.
6. Immediately run shutdown in the same session.
7. Verify Bus Master disabled and mappings released.
8. Preserve snapshots, JSON, kernel logs, and IORegistry state.
9. Cold-power-cycle before the next boot attempt.
10. On any quarantine result, do not retry before a full power cycle.

## 54. Gate E Acceptance Criteria

Gate E passes only when:

- All host and mock tests pass.
- Firmware package and every runtime role match compiled policy.
- r570 interface and target chipset match.
- Every GSP-visible host object has a validated prepared mapping.
- Radix3 and WPR2 layout tests pass.
- Bus Master is enabled only at the documented transition.
- FWSEC-FRTS, GSP reset, and booter-load pass their checks.
- GSP reports RISC-V active.
- `GSP_INIT_DONE` is received and fully validated.
- One r570 static-info RPC succeeds and is structurally valid.
- Normal shutdown completes the unloading RPC, acknowledgement, reset,
  FWSEC-SB, and booter-unload sequence.
- Bus Master reads disabled before mappings are completed.
- All non-quarantined mappings and reservations are released.
- No arbitrary firmware, RPC, MMIO, or address interface is exposed.
- Machine-readable results identify the exact source and firmware versions.

A successful boot without successful shutdown does not pass Gate E.

## 55. Deferred Test Record

If hardware execution is deferred, record the exact command, Mac model,
macOS/KDK, enclosure, GPU and PCI IDs, firmware package ID, reason, expected
state transitions, and remaining risks. Label results precisely as compiled,
host-tested, mock-tested, staged, boot-attempted, RPC-verified, or
hardware-verified.

## 56. Remaining Evidence Gaps

- First exact target board and VBIOS source path.
- r570 shared queue and message constants confirmation.
- Apple 16 KiB page to GSP 4 KiB Radix3 and log-page mapping behavior.
- Contiguous IOVA availability for required buffers.
- Complete r570 `GspSystemInfo` field policy.
- Exact Turing interrupt source used by GSP runtime messages.
- Target-hardware timing measurements for every deadline.
- Safe GSP/SEC2 containment if unload acknowledgement fails.
- Whether any public PCI reset is safe through the selected enclosure.
- Firmware redistribution terms for project packaging.

## 57. Entry Conditions for Gate F and Gate G

GPU memory and GPU virtual-address planning may proceed after Gate E host and
mock tests exist. Hardware implementation requires Gate E hardware verification,
including successful shutdown.

Later plans must preserve:

- GSP provider ownership of WPR2 and runtime mappings.
- No mapping release after GSP loss.
- Typed separation of IOVA, GPU VA, VRAM offset, and BAR address.
- No general RM passthrough UserClient.
- Bus Master and interrupt shutdown ordering.
