# Documentation Index

Status: living index for the current architecture and implementation plans

This directory contains the authoritative project architecture and staged
bring-up plans. It tracks document coverage, not implementation completion.
Unless a document records a stronger result, its contents are design and
source-audit work only.

## 1. Required Reading Order

1. Read the mandatory [engineering rules][agents].
2. Read the [scope and architecture baseline][architecture].
3. Read the Gate plan that owns the change being considered.
4. Read every prerequisite Gate plan referenced by that document.
5. Check the evidence gaps and acceptance criteria before implementation.
6. Update this index when a document is added, renamed, split, or completed.

Do not begin with a generation-specific register sequence while skipping the
architecture, lifecycle, DMA, or shutdown plans that constrain it.

## 2. Current Document Set

| Part | Gates | Document | Plan coverage |
| --- | --- | --- | --- |
| 1 | A-K | [Scope and Architecture][architecture] | Current baseline |
| 2 | A-B | [Kext Skeleton and Safe Startup][startup] | Portable core + service/adapter mock-tested; matching-KDK arm64e bundle link passed; load deferred |
| 3 | C-D | [Interrupt and DMA Bring-Up][interrupt-dma] | Complete for current design scope |
| 4 | E | [Firmware and GSP Bring-Up][gsp] | Complete for current design scope |
| 5 | F | [Memory Management and GPU VM][memory-vm] | In progress |
| 6 | KDK | [KDK Configuration and Platform Bring-Up][kdk] | KDK 26.5.2 (`25F84`) installed and matched; arm64e bundle link passed; signing/load deferred |
| 7 | A-K | [Kext Host Decoupling and Mock-Only Shim][host-shim] | Decision recorded; shim macro-aligned; host/mock-tested + real SDK compile-probed |
| 8 | A | [Gate A Deployment and Signing][gate-a-deploy] | P2 (UserClient + transport) implemented; tools deferred path CI-checked; P0/P1/P3 deferred |

Plan coverage does not mean compiled, host-tested, mock-tested, or
hardware-verified. No implementation status is inferred from this table.

### 2.1 Architecture Baseline

[Part 1][architecture] defines:

- Project goals, platform assumptions, and initial non-goals.
- Kext, broker, and frontend ownership boundaries.
- Native Turing and GSP-RM hardware-provider strategy.
- Typed UserClient ABI principles.
- ZLUDA, NVK, NAK, Rusticl, and compute frontend positioning.
- Source repository baselines.
- Gate A-K sequencing.

### 2.2 Gates A and B

[Part 2][startup] defines:

- Kext lifecycle and partial-initialization cleanup.
- PCI ownership and Bus Master disabled policy.
- PCI configuration snapshots and bounded capability walking.
- BAR inventory and kernel-only BAR0 mapping.
- `BOOT0` and `BOOT1` read allowlist and Turing identity validation.
- Basic GPU initialization readiness levels and current go/no-go boundary.
- Minimal diagnostic ABI, stable events, tests, and Gate A/B acceptance.

### 2.3 Gates C and D

[Part 3][interrupt-dma] defines:

- Interrupt source configuration with GPU sources kept masked.
- Work-loop context, bounded interrupt actions, drain, and storm containment.
- Kernel-owned `IODMACommand` mapping lifecycle.
- IOVA segment generation, width validation, and address privacy.
- Bus Master disabled operation throughout Gate C/D.
- Explicit deferral of device DMA and end-to-end GPU interrupt handling to
  Gate G.

### 2.4 Gate E

[Part 4][gsp] defines:

- Native and GSP-RM provider separation.
- Firmware manifests, upload transactions, digests, and provenance.
- Turing GSP-RM `570.144` firmware role policy.
- Host mappings, Radix3, WPR2, FWSEC, SEC2, booter, and shared queues.
- GSP boot, RPC readiness, bounded timeout, shutdown, and quarantine.
- Host, mock, and hardware diagnostics and Gate E acceptance criteria.

### 2.5 Gate F

[Part 5][memory-vm] currently defines:

- Typed CPU VA, Apple IOVA, VRAM offset, GPU VA, page-table, and BAR domains.
- VRAM and pinned-host-memory object boundaries.
- Native and GSP-backed MMU provider separation.
- Memory, address-space, and mapping state machines.
- A 49-bit native Turing GPU VA and a separate 47-bit DMA address limit.
- GP100/Turing 4 KiB page-table geometry and PDE/PTE encoding.
- Initial kind, compression, sparse, and page-size restrictions.
- Provider-specific VRAM inventories and a unified reservation ledger.
- Native VRAM-backed page-table objects and bounded CPU access requirements.
- Kernel-owned pinned host memory and normalized 4 KiB IOVA page inputs.
- Native PRAMIN visibility, targeted Turing TLB invalidation, and quarantine.
- Unbound root ownership and the Gate G channel instance-binding boundary.
- Required host and mock tests for format, backing, visibility, and lifetime.

Gate F still requires the work listed in
[Remaining Work After Native Visibility][gate-f-remaining].

### 2.6 Host-Testable Kext Development

[Part 7][host-shim] records the decision to advance Kext implementation on the
non-macOS workspace:

- Keep every IOKit touchpoint behind the single `KextStartupPlatform` adapter.
- Compile the real IOKit-coupled sources against the mock-only `kext/shim` and
  mock-test the actual classes.
- Treat the shim as a compile/link stand-in only; it never enters the target
  Kext, and every shim declaration remains an unverified KDK API candidate.
- Preserve wording discipline: shim results are host/mock-tested only.

## 3. Gate Map

Work advances only when the previous required Gate is repeatable and its
acceptance evidence is recorded.

| Gate | Required result | Owning plan | Document status |
| --- | --- | --- | --- |
| A | Kext lifecycle with no DMA enable | [Part 2][startup] / [Part 8][gate-a-deploy] | Portable core + service mock-tested; matching KDK 25F84 arm64e bundle link passed; signing/load deferred |
| B | Stable bounded BAR0 identity reads | [Part 2][startup] | Decoder and validators host-tested |
| C | Configure, mask, disable, and drain one interrupt source | [Part 3][interrupt-dma] | Plan written |
| D | Validate one Apple IOMMU mapping with Bus Master disabled | [Part 3][interrupt-dma] | Plan written |
| E | Reach queryable GSP readiness and safe shutdown or quarantine | [Part 4][gsp] | Plan written |
| F | Isolated VRAM and GPU VA map/unmap | [Part 5][memory-vm] | Plan in progress |
| G | Complete one fenced copy-engine transfer | Not written | Missing plan |
| H | Execute one fixed known compute kernel | Not written | Missing plan |
| I | Survive malformed UserClient input and client termination | Not written | Missing plan |
| J | Pass native runtime stress and fault injection | Not written | Missing plan |
| K | Begin Vulkan/OpenCL or CUDA compatibility integration | Not written | Missing plan |

The concise authoritative Gate definitions remain in
[Architecture Gates][architecture-gates].

## 4. Topic Index

| Topic | Primary sections |
| --- | --- |
| Goals and supported hardware | [Project Goal][project-goal], [Baseline Target][baseline-target] |
| Initial exclusions | [Architecture Non-Goals][non-goals], [Gate F Safety][gate-f-safety] |
| Platform feasibility | [Platform Reality][platform-reality], [Display and Metal][display-metal] |
| Kext, broker, and frontend split | [Top-Level Architecture][top-level], [Kernel/User Boundary][kernel-user] |
| Native versus GSP providers | [Hardware Core Strategy][hardware-core], [GSP Providers][gsp-providers] |
| UserClient principles | [ABI Principles][abi-principles], [Startup Diagnostic ABI][startup-abi] |
| Kext lifecycle | [Startup State Machine][startup-state], [Unified Shutdown][startup-shutdown] |
| PCI configuration | [PCI Snapshot][pci-snapshot], [Command Policy][command-policy] |
| BAR0 and identity | [BAR Validation][bar-validation], [BAR0 Allowlist][bar0-allowlist] |
| Basic GPU initialization feasibility | [Basic Initialization][basic-initialization] |
| KDK target and platform adapter | [KDK Configuration][kdk], [KDK API Checklist][kdk-checklist] |
| Host-testable kext and mock shim | [Host Decoupling Decision][host-shim], [Adapter Mapping][adapter-mapping] |
| IOKit macro alignment and KDK probe | [ADR 0001][adr-0001] |
| Interrupt lifecycle | [Interrupt Components][interrupt-components], [Interrupt Teardown][interrupt-teardown] |
| Interrupt isolation | [Quiet Window][quiet-window], [Storm Protection][storm-protection] |
| Apple IOMMU mapping | [DMA Components][dma-components], [Prepare Mapping][prepare-mapping] |
| IOVA validation | [Address Width][address-width], [Segment Validation][segment-validation] |
| Firmware trust | [Firmware Trust][firmware-trust], [Runtime Manifest][firmware-manifest] |
| Firmware upload ABI | [Firmware Upload][firmware-upload], [Firmware Objects][firmware-objects] |
| GSP memory and WPR2 | [GSP Address Domains][gsp-addresses], [WPR2 Layout][wpr-layout] |
| Radix3 and queues | [Radix3 Preparation][radix3], [Shared Queues][shared-queues] |
| GSP boot | [Boot State Machine][gsp-boot-state], [Turing Boot Sequence][gsp-boot] |
| GSP RPC | [RPC Transport][gsp-rpc], [R570 System Info][gsp-system-info] |
| GSP failure containment | [Boot Failure][gsp-failure], [Quarantine][gsp-quarantine] |
| GSP shutdown | [Shutdown State Machine][gsp-shutdown-state], [Shutdown Sequence][gsp-shutdown] |
| Memory object model | [Memory Objects][memory-objects], [Memory Components][memory-components] |
| Address domains | [Gate F Address Domains][memory-addresses], [GSP Address Domains][gsp-addresses] |
| GPU VM state | [Gate F State Machines][memory-states], [Provider Separation][mmu-providers] |
| Turing GPU VA geometry | [GPU VA Width][gpu-va-width], [Page-Table Geometry][pt-geometry] |
| PDE and PTE formats | [PDE Encoding][pde-encoding], [PTE Encoding][pte-encoding] |
| Page sizes and kind policy | [Page Sizes][page-sizes], [Kind Policy][kind-policy] |
| VRAM inventory and allocator | [VRAM Inventory][vram-inventory], [Reservation Ledger][vram-ledger] |
| Native page-table backing | [Page-Table Backing][pt-backing], [CPU Access][pt-cpu-access] |
| Pinned host memory | [Pinned Host Memory][pinned-host], [IOVA Normalization][iova-normalization] |
| Native PRAMIN visibility | [PRAMIN Writer][pramin-writer], [Write Visibility][pt-visibility] |
| Turing TLB invalidation | [Targeted Invalidation][tlb-invalidation], [Unmap Ordering][native-unmap] |
| Root ownership and binding | [Root Ownership][root-ownership], [Native Map Publication][native-map] |
| ZLUDA and CUDA | [ZLUDA Position][zluda-position], [Compute API Strategy][compute-strategy] |
| Source baselines | [Source Baseline][source-baseline], [GSP Source Baseline][gsp-source] |

## 5. Test and Diagnostic Index

| Area | Tests and tools | Acceptance or deferred record |
| --- | --- | --- |
| Lifecycle, PCI, BAR0 | [Gate A/B Tests][startup-tests] | [Gate A/B Acceptance][startup-acceptance], [Gate A/B Deferral][gate-ab-deferral] |
| Kext service and shim | [Service/Adapter Mock Tests][startup-shim-tests] | [Gate A/B Deferral][gate-ab-deferral] |
| Interrupt and IOMMU | [Gate C/D Tests][interrupt-dma-tests] | [Gate C Acceptance][gate-c-acceptance], [Gate D Acceptance][gate-d-acceptance] |
| Firmware and GSP | [Gate E Host Tests][gsp-host-tests], [Gate E Tools][gsp-tools] | [Gate E Acceptance][gsp-acceptance] |
| Gate F memory and MMU | [Format Tests][memory-format-tests], [Backing Tests][memory-backing-tests], [Visibility Tests][memory-visibility-tests] | Gate F acceptance not yet written |

All future hardware tools must print source version, ABI version, device
identity, bounded timeout or iteration settings, and a machine-readable result.
Deferred execution must identify the exact command, required hardware and KDK,
reason, expected success criteria, and remaining risk.

## 6. Evidence and Validation Vocabulary

| Term | Meaning |
| --- | --- |
| Source-confirmed | Supported by an exact local upstream path and symbol, public specification, or official platform documentation |
| Hardware-confirmed | Observed on the selected Mac, enclosure, and GPU with a reproducible diagnostic and captured result |
| Unverified | Plausible or planned, but not permitted to become a hardware, ABI, timeout, or lifecycle assumption |
| Compiled | The selected source compiled for the stated target; no runtime behavior is implied |
| Host-tested | Host-only parsing, arithmetic, serialization, or state tests passed |
| Mock-tested | Mock platform startup, failure injection, and cleanup tests passed |
| Staged | Firmware or memory preparation completed without claiming hardware execution |
| RPC-verified | The selected GSP RPC completed and its response passed structural validation |
| Hardware-verified | The stated Gate acceptance procedure passed on the recorded target configuration |

Use the narrowest term supported by captured evidence. A compiled or
host-tested result must not be described as hardware-verified.

## 7. Cross-Cutting Safety Index

| Invariant | Primary location |
| --- | --- |
| Bus Master disabled before controlled device DMA | [Gate G Bus Master Entry][gate-g-bus-master] |
| Gate C/D do not claim device DMA | [Device DMA Deferral][device-dma-deferral] |
| Interrupts disabled and drained before resource release | [Interrupt Teardown][interrupt-teardown] |
| Prepared mappings live for the entire GPU-use interval | [DMA State Model][dma-state] |
| Firmware mappings survive uncertain GSP stop | [GSP Quarantine][gsp-quarantine] |
| GSP shutdown precedes Bus Master disable and mapping completion | [GSP Shutdown][gsp-shutdown] |
| Page tables are invalidated before backing release | [Gate F Safety][gate-f-safety] |
| CPU physical addresses are never substituted for Apple IOVAs | [Gate F Address Domains][memory-addresses] |
| No arbitrary MMIO or GSP RPC reaches a client | [ABI Principles][abi-principles] |
| Display and Metal remain outside initial compute bring-up | [Display and Metal][display-metal] |

## 8. Missing Plans

The KDK target configuration is now written in [Part 6][kdk], and the Gate A
deployment plan is now written in [Part 8][gate-a-deploy]. The next
documentation work remains:

1. Complete Gate F host-memory cache policy, GSP-RM VMM, diagnostics, hardware
   validation procedure, and acceptance criteria.
2. Write Gate G FIFO, channel, USERD, GPFIFO, copy engine, fence, device DMA,
   and end-to-end non-stall interrupt plan.
3. Write Gate H compute engine and fixed known-kernel plan.
4. Write Gate I production UserClient ABI, authorization, quotas, malformed
   input, cancellation, and client-exit plan.
5. Write Gate J native compute runtime, scheduler, timeline, recovery, stress,
   and fault-injection plan.
6. Write Gate K NVK/NAK, Rusticl/OpenCL, ZLUDA/CUDA, arm64 broker, and Rosetta
   frontend integration plan.
7. Security, compatibility, and release documentation remain pending. The
   provenance and licensing records now exist: `LICENSE` (GPL-2.0-only) and
   `PROVENANCE.md` at the workspace root, with SPDX headers on every source
   file.

No later Gate implementation should begin because its row exists here. It
requires an approved detailed plan with prerequisites, failure behavior,
tests, acceptance criteria, and evidence gaps.

## 9. Documentation Conventions

- Main staged plans use the `NN-kebab-case.md` naming convention.
- Each plan starts with its Part, Gate ownership, and a precise status line.
- Each plan records preconditions, scope, safety boundaries, evidence, failure
  behavior, tests, acceptance criteria, and remaining gaps.
- Exact source references use the recorded pinned commit and the exact file
  and symbol path, per `docs/00-scope-and-architecture.md` Section 13.
- Register writes require provenance and lifecycle preconditions.
- Architecture changes update Part 1 or add an architecture decision record
  before implementation resumes.
- Document completion and implementation completion are tracked separately.
- New or renamed documents update this index in the same change.

## 10. Status Update Checklist

When advancing a document or Gate, update all applicable records:

1. Change the document status line without overstating verification.
2. Update the Gate Map and Current Document Set in this index.
3. Add or update host, mock, and hardware test references.
4. Record exact deferred commands and target configuration if tests cannot run.
5. Update remaining evidence gaps.
6. Update the architecture baseline when ownership, sequencing, or Gate meaning
   changes.
7. Preserve exact source provenance and license information for adapted logic.

[agents]: ../AGENTS.md
[architecture]: 00-scope-and-architecture.md
[startup]: 01-kext-skeleton-and-startup.md
[interrupt-dma]: 02-interrupt-and-dma-bringup.md
[gsp]: 03-firmware-and-gsp-bringup.md
[memory-vm]: 04-memory-and-gpu-vm.md
[kdk]: 05-kdk-configuration-and-platform-bringup.md
[host-shim]: 06-kext-host-decoupling-and-shim.md
[gate-a-deploy]: 07-gate-a-deployment-and-signing.md
[adr-0001]: adr/0001-kdk-compile-probe-and-io-kit-macro-alignment.md
[project-goal]: 00-scope-and-architecture.md#1-project-goal
[baseline-target]: 00-scope-and-architecture.md#2-baseline-target
[non-goals]: 00-scope-and-architecture.md#3-explicit-non-goals-for-initial-bring-up
[platform-reality]: 00-scope-and-architecture.md#4-platform-reality
[top-level]: 00-scope-and-architecture.md#5-top-level-architecture
[kernel-user]: 00-scope-and-architecture.md#6-kernel-and-user-space-boundary
[hardware-core]: 00-scope-and-architecture.md#7-hardware-core-strategy
[abi-principles]: 00-scope-and-architecture.md#9-userclient-abi-principles
[zluda-position]: 00-scope-and-architecture.md#10-zluda-compatibility-position
[compute-strategy]: 00-scope-and-architecture.md#11-compute-api-strategy
[display-metal]: 00-scope-and-architecture.md#12-display-and-metal-boundary
[source-baseline]: 00-scope-and-architecture.md#13-source-baseline
[architecture-gates]: 00-scope-and-architecture.md#14-architecture-gates
[startup-state]: 01-kext-skeleton-and-startup.md#6-startup-state-machine
[pci-snapshot]: 01-kext-skeleton-and-startup.md#8-pci-configuration-snapshot
[command-policy]: 01-kext-skeleton-and-startup.md#83-command-register-policy
[bar-validation]: 01-kext-skeleton-and-startup.md#9-bar-inventory-and-bar0-validation
[bar0-allowlist]: 01-kext-skeleton-and-startup.md#10-bar0-read-allowlist
[basic-initialization]: 01-kext-skeleton-and-startup.md#26-basic-gpu-initialization-feasibility
[startup-shutdown]: 01-kext-skeleton-and-startup.md#12-unified-shutdown-model
[startup-abi]: 01-kext-skeleton-and-startup.md#18-minimal-diagnostic-abi
[startup-tests]: 01-kext-skeleton-and-startup.md#20-required-test-programs
[startup-shim-tests]: 01-kext-skeleton-and-startup.md#208-mock-test-real-service-adapter-and-platform-wrapper
[startup-acceptance]: 01-kext-skeleton-and-startup.md#22-acceptance-criteria
[gate-ab-deferral]: deferred-tests-gate-ab.md
[kdk-checklist]: 05-kdk-configuration-and-platform-bringup.md#9-kdk-api-verification-checklist
[adapter-mapping]: 05-kdk-configuration-and-platform-bringup.md#8-startupplatform-kdk-adapter
[device-dma-deferral]: 02-interrupt-and-dma-bringup.md#21-plan-revision-device-dma-deferred
[interrupt-components]: 02-interrupt-and-dma-bringup.md#7-proposed-interrupt-components
[storm-protection]: 02-interrupt-and-dma-bringup.md#12-storm-protection-framework
[interrupt-teardown]: 02-interrupt-and-dma-bringup.md#13-interrupt-teardown-order
[dma-components]: 02-interrupt-and-dma-bringup.md#14-proposed-dma-components
[dma-state]: 02-interrupt-and-dma-bringup.md#15-dma-state-model
[address-width]: 02-interrupt-and-dma-bringup.md#17-address-width-policy
[prepare-mapping]: 02-interrupt-and-dma-bringup.md#19-d1-prepare-the-apple-iommu-mapping
[segment-validation]: 02-interrupt-and-dma-bringup.md#202-segment-validation
[quiet-window]: 02-interrupt-and-dma-bringup.md#22-c2-quiet-window-and-isolation-test
[gate-g-bus-master]: 02-interrupt-and-dma-bringup.md#26-gate-g-conditions-for-first-bus-master-enable
[interrupt-dma-tests]: 02-interrupt-and-dma-bringup.md#30-required-host-and-mock-tests
[gate-c-acceptance]: 02-interrupt-and-dma-bringup.md#34-gate-c-acceptance-criteria
[gate-d-acceptance]: 02-interrupt-and-dma-bringup.md#35-gate-d-acceptance-criteria
[gsp-providers]: 03-firmware-and-gsp-bringup.md#2-native-turing-and-gsp-rm-providers
[firmware-trust]: 03-firmware-and-gsp-bringup.md#6-firmware-trust-architecture
[gsp-source]: 03-firmware-and-gsp-bringup.md#8-source-baseline
[firmware-manifest]: 03-firmware-and-gsp-bringup.md#13-runtime-manifest-schema
[firmware-upload]: 03-firmware-and-gsp-bringup.md#15-firmware-upload-abi
[firmware-objects]: 03-firmware-and-gsp-bringup.md#16-kernel-firmware-object-model
[gsp-addresses]: 03-firmware-and-gsp-bringup.md#20-gsp-memory-address-domains
[wpr-layout]: 03-firmware-and-gsp-bringup.md#26-turing-wpr2-layout
[radix3]: 03-firmware-and-gsp-bringup.md#35-firmware-image-and-radix3-preparation
[shared-queues]: 03-firmware-and-gsp-bringup.md#36-shared-queue-preparation
[gsp-system-info]: 03-firmware-and-gsp-bringup.md#37-r570-system-information-adaptation
[gsp-boot-state]: 03-firmware-and-gsp-bringup.md#38-hardware-boot-state-machine
[gsp-boot]: 03-firmware-and-gsp-bringup.md#39-turing-boot-sequence
[gsp-rpc]: 03-firmware-and-gsp-bringup.md#40-rpc-transport-rules
[gsp-failure]: 03-firmware-and-gsp-bringup.md#42-boot-failure-boundary
[gsp-quarantine]: 03-firmware-and-gsp-bringup.md#43-quarantine-state
[gsp-shutdown-state]: 03-firmware-and-gsp-bringup.md#44-normal-gsp-shutdown-state-machine
[gsp-shutdown]: 03-firmware-and-gsp-bringup.md#45-shutdown-sequence
[gsp-host-tests]: 03-firmware-and-gsp-bringup.md#50-required-host-tests
[gsp-tools]: 03-firmware-and-gsp-bringup.md#52-hardware-tools
[gsp-acceptance]: 03-firmware-and-gsp-bringup.md#54-gate-e-acceptance-criteria
[gate-f-safety]: 04-memory-and-gpu-vm.md#2-fixed-safety-boundary
[memory-addresses]: 04-memory-and-gpu-vm.md#3-address-domains
[memory-objects]: 04-memory-and-gpu-vm.md#4-memory-object-types
[memory-components]: 04-memory-and-gpu-vm.md#5-internal-components
[mmu-providers]: 04-memory-and-gpu-vm.md#6-provider-separation
[memory-states]: 04-memory-and-gpu-vm.md#7-gate-f-state-machines
[gpu-va-width]: 04-memory-and-gpu-vm.md#11-gpu-va-width-and-address-decomposition
[page-sizes]: 04-memory-and-gpu-vm.md#12-native-page-size-capabilities
[pt-geometry]: 04-memory-and-gpu-vm.md#13-four-kib-page-table-geometry
[pde-encoding]: 04-memory-and-gpu-vm.md#14-page-directory-pointer-encoding
[pte-encoding]: 04-memory-and-gpu-vm.md#15-four-kib-pte-encoding
[kind-policy]: 04-memory-and-gpu-vm.md#16-kind-and-compression-policy
[memory-format-tests]: 04-memory-and-gpu-vm.md#18-required-host-tests-for-this-block
[vram-inventory]: 04-memory-and-gpu-vm.md#21-provider-specific-vram-inventory
[vram-ledger]: 04-memory-and-gpu-vm.md#22-vram-reservation-ledger
[pt-backing]: 04-memory-and-gpu-vm.md#24-native-page-table-backing
[pt-cpu-access]: 04-memory-and-gpu-vm.md#25-native-page-table-cpu-access
[pinned-host]: 04-memory-and-gpu-vm.md#26-pinned-host-memory-object
[iova-normalization]: 04-memory-and-gpu-vm.md#27-host-iova-preparation-and-normalization
[memory-backing-tests]: 04-memory-and-gpu-vm.md#30-required-tests-for-this-block
[pramin-writer]: 04-memory-and-gpu-vm.md#34-bounded-pramin-page-table-writer
[pt-visibility]: 04-memory-and-gpu-vm.md#35-page-table-write-visibility
[tlb-invalidation]: 04-memory-and-gpu-vm.md#36-turing-targeted-tlb-invalidation
[native-map]: 04-memory-and-gpu-vm.md#37-native-map-publication-sequence
[native-unmap]: 04-memory-and-gpu-vm.md#38-native-unmap-and-destroy-ordering
[root-ownership]: 04-memory-and-gpu-vm.md#39-root-ownership-and-gate-g-binding-boundary
[memory-visibility-tests]: 04-memory-and-gpu-vm.md#40-required-tests-for-this-block
[gate-f-remaining]: 04-memory-and-gpu-vm.md#41-remaining-work-after-native-visibility-and-invalidation
