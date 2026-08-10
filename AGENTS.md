# Engineering Rules

This file defines mandatory working rules for every contributor and coding
agent in this workspace. The project is a kernel-level GPU driver. Incorrect
assumptions can cause data corruption, kernel panics, hardware hangs, or DMA
outside an authorized mapping. Safety, traceability, and reviewability take
priority over implementation speed.

## 1. Scope of These Rules

These rules apply to:

- Kext and IOKit code.
- UserClient and broker code.
- GPU firmware, MMIO, DMA, memory-management, FIFO, and compute code.
- ZLUDA, CUDA, Vulkan, OpenCL, NVK, and NAK integration work.
- Build scripts, tools, tests, fixtures, and documentation.
- Imported or adapted code from Nouveau, Mesa, NVIDIA open modules, XNU,
  IOPCIFamily, envytools, ZLUDA, and any later reference source.

The current architecture baseline is `docs/00-scope-and-architecture.md`.
Detailed implementation must follow the staged plans under `docs/`.

## 2. Plan-Driven Development

All implementation work must follow an approved written plan.

- Read the relevant plan before changing code.
- Implement only the current phase and its explicitly listed prerequisites.
- Do not pull later-phase features into an earlier milestone for convenience.
- Do not weaken a safety boundary to make a test pass.
- Do not treat an aspirational architecture section as an implemented fact.
- Record the exact gate or acceptance criterion that a change addresses.
- Keep patches small enough to map clearly to one planned step.

If the code needs to diverge from the plan:

1. Stop the affected implementation work.
2. Identify the conflicting evidence or newly discovered constraint.
3. Update the plan or add an architecture decision record.
4. State the migration and rollback impact.
5. Resume implementation only after the new design is internally consistent.

Do not silently redesign interfaces while writing code. Do not add speculative
abstractions for possible future generations or operating systems unless the
current plan explicitly requires the extension point.

## 3. Evidence Before Design

Do not guess hardware, kernel, ABI, firmware, or synchronization details.

Every non-trivial design fact must be classified as one of:

- **Source-confirmed:** supported by an exact upstream source path and symbol,
  public specification, or official platform documentation.
- **Hardware-confirmed:** observed on the target Mac, enclosure, and GPU with a
  reproducible diagnostic and captured result.
- **Unverified:** plausible but not yet proven.

Unverified facts may appear in research notes, but must not be encoded as:

- Register writes or masks.
- Polling conditions or timeouts.
- BAR indices or aperture sizes.
- DMA address-width or coherency assumptions.
- Firmware layouts or boot sequences.
- GPU page-table formats.
- Interrupt acknowledgement sequences.
- UserClient ABI fields.
- Object lifetime or recovery behavior.
- Security or entitlement assumptions.

When evidence conflicts, preserve both observations, identify the source
versions and hardware involved, and resolve the difference before coding.

## 4. Search and Verification Requirements

Search the recorded reference sources before using external summaries or
memory. The reference snapshots are not vendored in this workspace. Their
pinned commits are recorded in `docs/00-scope-and-architecture.md`
Section 13, and the exact file and symbol references are recorded in the
owning plan and in inline source-provenance comments. Restore a pinned
snapshot at the recorded commit before deep per-file auditing.

Preferred reference records:

- `docs/00-scope-and-architecture.md` Section 13 (source commits and paths)
- `docs/03-firmware-and-gsp-bringup.md` Section 8 (GSP source baseline)
- `docs/06-kext-host-decoupling-and-shim.md` Section 5 (shim provenance)
- `kext/` inline provenance comments for adapted declarations

Required search practice:

- Search for the definition, all relevant call sites, and teardown path.
- Follow both success and error paths.
- Check generation-specific implementations, not only a generic interface.
- Check whether a path is native, GSP-backed, legacy, or test-only.
- Check the recorded pinned commit before relying on line numbers from
  elsewhere.
- Prefer exact file and symbol references over statements such as "Nouveau
  does this".
- Verify constants against the code that consumes them.
- Verify structure packing, widths, endianness, and alignment on both sides of
  every ABI.
- Search for existing tests and known failure handling before adding a new
  mechanism.

When external research is necessary:

- Prefer Apple, NVIDIA, Khronos, PCI-SIG, or project-maintainer sources.
- Record the URL, publication/version date when available, and access date.
- Distinguish public API guarantees from reverse-engineered private behavior.
- Do not present Hackintosh patches as proof of a complete driver interface.
- Do not present Linux AArch64 support as proof of Darwin arm64 compatibility.

If a source cannot be accessed or a search is interrupted, record the gap and
continue only with facts already established. Never fill a research gap with a
design guess.

## 5. Code Style

Use the language and style already selected by the project plan. For new Kext
code, use conservative C++ suitable for IOKit and the target KDK.

General formatting rules:

- Use ASCII unless a file already requires another encoding.
- Use 4 spaces for indentation. Do not use tabs for indentation.
- Keep lines at or below 100 columns where practical.
- Use braces for every control-flow body, including one-line bodies.
- Put one statement per line.
- Keep declarations close to first use.
- Use fixed-width integer types at hardware and ABI boundaries.
- Use explicit casts only where the conversion is intentional and reviewed.
- Do not use preprocessor macros when a typed constant or function is adequate.
- Keep includes minimal and ordered: project header, platform headers, standard
  or shared headers.
- Apply one naming convention consistently within each component.
- Run the selected formatter when one exists; do not perform unrelated bulk
  formatting.

Kernel-specific rules:

- No exceptions.
- No RTTI.
- No unbounded recursion.
- No variable-length stack arrays.
- No large stack allocations.
- No blocking allocation, `IODMACommand::prepare`, or equivalent operation in
  interrupt context or while holding a spin lock.
- No user-provided pointer dereference without the correct memory descriptor
  and lifetime.
- No raw ownership hidden behind an unannotated pointer.
- Pair every prepare/map/retain/open operation with a visible and testable
  complete/unmap/release/close path.
- Destructors and shutdown paths must tolerate partially initialized objects.

Use compiler warnings as errors for project code unless the plan records a
specific KDK compatibility exception.

## 6. Readability and Maintainability

Code must explain its invariants through structure and names.

- Prefer the smallest correct implementation.
- Keep a function focused on one lifecycle step or invariant.
- Split a function when its cleanup path becomes difficult to audit.
- Avoid generic helpers whose only purpose is reducing a few repeated lines.
- Prefer typed enums and state objects over boolean combinations.
- Prefer explicit state transitions over inferred readiness.
- Make ownership and synchronization visible in names and types.
- Name units in identifiers when ambiguity is possible, such as
  `timeoutUs`, `sizeBytes`, and `gpuVaPages`.
- Name addresses by domain: CPU virtual address, physical address, IOVA, GPU
  virtual address, BAR offset, and VRAM offset are not interchangeable.
- Keep generation-specific constants in generation-specific files.
- Do not mix IOKit calls into chipset-specific register programming code.
- Do not mix UserClient parsing into the hardware provider.

Comments should explain:

- A hardware or ordering invariant.
- Why an operation is safe at that lifecycle state.
- Why a barrier, read-back, cache operation, or delay is required.
- Which upstream source or hardware observation establishes unusual behavior.
- Why an apparently simpler implementation is unsafe.

Comments must not restate obvious code. A copied hardware sequence requires a
source reference in the surrounding documentation or an adjacent concise
provenance comment.

## 7. Error Handling and Cleanup

Every operation must have deterministic failure behavior.

- Check every allocation, mapping, provider call, and hardware timeout.
- Preserve the first meaningful error while still completing cleanup.
- Make cleanup idempotent.
- Tear down in reverse acquisition order.
- Disable new submissions before draining asynchronous work.
- Disable and drain interrupts before releasing MMIO or provider ownership.
- Stop DMA and disable bus mastering before releasing DMA mappings when the
  hardware state permits it.
- Never release memory that may still be referenced by the GPU.
- Convert unrecoverable GPU failures into one device-lost transition.
- Wake all waiters with an error when the device becomes lost.
- Treat process termination as a normal cleanup path, not an exceptional case.

Timeout values must be named, bounded, documented, and justified by a source or
measurement. A timeout must end in a defined state; it must not simply return
while hardware can continue touching freed resources.

## 8. MMIO, DMA, and Concurrency Safety

MMIO rules:

- BAR mappings remain kernel-only.
- Validate every offset and width against the mapped aperture.
- Start with a read-only register allowlist.
- Add a write only with an exact source reference and lifecycle precondition.
- Use the required memory barrier and posted-write read-back sequence.
- Never expose arbitrary MMIO through a debug UserClient.
- Rate-limit unknown interrupt and fault logging.

DMA rules:

- Bus Master remains disabled until a prepared IOMMU mapping exists and the
  device path that will use it is controlled.
- Use IOKit DMA addresses, not CPU physical addresses, in GPU mappings.
- Keep `prepare` and `complete` paired for the full GPU-use interval.
- Validate address width, segment count, segment length, and alignment.
- Explicitly synchronize non-coherent memory in the correct direction.
- Keep mappings alive until all referencing fences have completed.
- Test unmapped and out-of-range DMA as negative cases without deliberately
  risking an uncontrolled system panic.

Concurrency rules:

- Document the lock or work-loop context required by each mutable subsystem.
- Define a global lock order before introducing a second nested lock.
- Interrupt handlers perform bounded acknowledgement and queue deferred work.
- Do not wait for GPU completion while holding a lock required by completion.
- Use atomic state only for simple values with explicitly documented ordering.
- Serialize lifecycle transitions through one command gate or equivalent
  mechanism.

## 9. ABI Requirements

All kernel/user and process/broker protocols must be versioned and typed.

- Use fixed-width types and explicit reserved fields.
- Put `size` and `version` in extensible public structures.
- Require reserved fields to be zero.
- Validate selector, structure size, flags, counts, offsets, and arithmetic.
- Use generated handles with type and generation validation.
- Never expose kernel pointers, physical addresses, IOVA values, or raw object
  addresses.
- Define cancellation and client-exit behavior for every asynchronous call.
- Maintain compatibility only when there is a real external consumer or stored
  data requirement. Otherwise update all components together.
- Add ABI conformance tests for native arm64 and Rosetta x86_64 clients.

The broker protocol is an untrusted boundary even when both binaries are signed.
Do not use unchecked deserialization for client-provided messages.

## 10. Documentation Must Track the Code

Documentation is part of the implementation, not a later cleanup task.

Update the relevant document in the same change when code alters:

- Architecture or component ownership.
- Startup, shutdown, reset, or recovery order.
- Hardware state-machine transitions.
- MMIO registers or firmware sequences.
- DMA, cache, or memory-ordering behavior.
- UserClient or broker ABI.
- Supported devices, operating systems, or feature levels.
- Test procedure, expected output, or known limitations.
- Source provenance or license obligations.

Each staged plan must show:

- Preconditions.
- Exact implementation tasks.
- Safety invariants.
- Failure and rollback behavior.
- Required test programs.
- Acceptance criteria.
- Evidence still missing.

When implementation reveals that a document is wrong, correct the document
immediately. Do not leave a knowingly inaccurate plan for later.

## 11. Testing Policy

Tests do not always need to be executed immediately, because target Apple
Silicon hardware, a signed Kext, a specific GPU, or Reduced Security may be
unavailable. Test programs still must be designed and written as part of the
implementation.

Every implementation change must include the appropriate tests or diagnostic
programs before the work is considered complete.

Required test categories:

- Host-only unit tests for parsing, arithmetic, handles, state transitions,
  validation, and serialization.
- Mock-platform tests for partial startup and reverse-order cleanup.
- Kext/UserClient negative tests for malformed input and unauthorized access.
- Target-hardware diagnostics for PCI, BAR, interrupt, DMA, firmware, copy,
  compute, and recovery phases.
- Stress tests for repeated create/destroy, process exit, timeout, and fault
  handling.
- ABI tests for arm64 and Rosetta x86_64 frontends.

Hardware test programs must:

- Be separate from production control paths.
- Print the source version, ABI version, device identity, and test seed.
- Use bounded allocations, iteration counts, and timeouts.
- Default to non-destructive operations.
- Require an explicit flag for destructive or reset-related operations.
- Produce machine-readable results in addition to concise human-readable logs.
- Clean up after success, failure, timeout, signal, and client termination.

If tests are not run, record:

- The exact test command that should be run.
- The required hardware and macOS/KDK configuration.
- Why execution was deferred.
- The expected success criteria.
- The risks that remain unverified.

Do not claim that a feature works when only compilation or a mock test passed.
Use the terms "compiled", "host-tested", "mock-tested", and
"hardware-verified" precisely.

## 12. Test-First Hardware Bring-Up

Each hardware phase must have a diagnostic before production API exposure.

Minimum sequence:

1. Kext lifecycle test with no MMIO and Bus Master disabled.
2. PCI configuration snapshot and validation tool.
3. BAR0 bounded read-only identity test.
4. Interrupt configure, trigger-observe, disable, and drain test.
5. One bounded IOMMU DMA mapping test.
6. Firmware/GSP state and RPC diagnostic.
7. VRAM allocator and GPU page-table tests.
8. Copy-engine transfer and fence test.
9. Fixed known compute-kernel test.
10. Malformed UserClient request and client-crash stress tests.

Do not merge a phase into the general runtime before its standalone diagnostic
exists, even if that diagnostic cannot yet be run on the current machine.

## 13. Logging and Diagnostics

Logs must support diagnosis without leaking privileged addresses.

- Assign stable event IDs to lifecycle transitions and failures.
- Include device identity and current state in significant errors.
- Do not log kernel pointers, physical addresses, IOVA values, firmware
  contents, or user data in normal builds.
- Keep verbose register traces behind a development-only build option.
- Use bounded ring buffers for interrupt and fault records.
- Record the first fatal fault and a count of subsequent suppressed faults.
- Make diagnostic snapshots immutable once a device-lost transition begins.

## 14. Security Requirements

- Treat all UserClient and broker clients as untrusted.
- Apply least privilege to every selector and entitlement.
- Publish no service until the device has reached the planned safe state.
- Validate firmware identity, size, version, and digest before use.
- Keep debug operations out of release personalities.
- Do not implement arbitrary read/write register selectors.
- Apply per-client quotas for objects, memory, mappings, and submissions.
- Ensure stale handles and cross-client handles are rejected.
- Fuzz parsers and ABI validation in host-only tests.
- Document any use of private KPI or entitlement as a distribution blocker.

## 15. Source Reuse and Licensing

Before copying or adapting source:

- Record the source repository, commit, file, symbol, and license.
- Check the file's SPDX identifier and all included/generated dependencies.
- Prefer MIT-licensed Nouveau and Mesa hardware logic where it is sufficient.
- Do not assume all Linux integration code is portable or permissively
  licensed.
- Audit NVIDIA generated and OS-agnostic files individually.
- Keep firmware redistribution separate from source-code licensing.
- Preserve required notices and attribution.
- Do not copy private Apple headers or binaries into the project.
- Do not use compatibility names or trademarks in a way that implies vendor
  endorsement.

Maintain a provenance manifest before preparing any distributable build.

## 16. Review Checklist

Before marking a change complete, confirm:

- The change maps to a current documented plan item.
- Hardware and ABI details have evidence, not assumptions.
- Success, failure, partial-init, and teardown paths are implemented.
- Address domains and units are explicit.
- Concurrency and lifetime invariants are documented.
- User-controlled values are fully validated.
- Required tests and diagnostics are present.
- Deferred test execution is documented accurately.
- Relevant plans and architecture documents are updated.
- Source provenance and licenses are recorded.
- No unrelated code or formatting was changed.

If any item cannot be confirmed, the work remains incomplete.
