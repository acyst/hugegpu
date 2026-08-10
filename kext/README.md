# Gate A/B Kext Worktree

This directory implements only the current Gate A/B skeleton from
`docs/01-kext-skeleton-and-startup.md`.

Current status:

- `Info.plist` has an empty `IOKitPersonalities` dictionary and cannot match a
  device.
- Target configuration is recorded: macOS 26.0 (build `25A353`), KDK
  `Kernel Debug Kit 26 build 25A353`, and GPU NVIDIA GeForce RTX 2080 (TU104).
  The exact installed build and the RTX 2080 subsystem ID remain to be
  captured. KPI version strings in `OSBundleLibraries` are stale placeholders
  (`8.0.0`) and are marked `PendingKdkVerification` until the KDK is installed.
- Signing is deferred for bring-up; see
  `docs/05-kdk-configuration-and-platform-bringup.md` Section 7.
- `NvidiaGpuService` now drives the portable `StartupController` through the
  `KextStartupPlatform` adapter. It is a `LifecycleOnly` skeleton: it maps no
  BAR, changes no PCI command bit, configures no interrupt, prepares no DMA,
  and only registers the diagnostic service publication. `stop`,
  `willTerminate`, `didTerminate`, `systemWillShutdown`, and `free` all converge
  on the controller's unified idempotent shutdown.
- `KextStartupPlatform` is the only IOKit-touching `StartupPlatform`
  implementation. Its LifecycleOnly operations are concrete; the PCI
  command-mutation and BAR0/identity operations remain fail-closed until the
  KDK command/status and mapping audits are complete.
- `PciDevice` intentionally exposes no command mutation until the target KDK's
  command/status write behavior is audited.
- `MmioRegion` has a read-only Gate B allowlist containing only `BOOT0` and
  `BOOT1`; reads are permitted only in the exact `Bar0Mapped` acquisition state.
- `StartupController` implements the portable three-mode acquisition sequence,
  ownership ledger, dependency-aware reverse cleanup, and retry of retained
  cleanup obligations. It is host/mock-tested and is wired to the KDK-specific
  `KextStartupPlatform` adapter.
- The mock-only IOKit shim under `kext/shim` lets the real service, adapter,
  `PciDevice`, and `MmioRegion` sources compile on this Linux host and be
  exercised by `NvidiaGpuServiceTests`, `PciDeviceTests`, and `MmioRegionTests`.
  Every shim declaration maps to a pinned local reference and remains an
  unverified KDK API candidate recorded in `docs/05` Section 9. The shim never
  enters the target Kext; the KDK build uses the real headers.
- `DiagnosticEventState` records typed lifecycle and error events with a stable
  first error and a saturating suppressed-error count.
- `DiagnosticSnapshotBuilder` and `DiagnosticSnapshotStore` construct, validate,
  publish, replace, withdraw, and release immutable diagnostic snapshots without
  any IOKit or hardware dependency. Publication is one atomic unit and a rejected
  replacement leaves the prior snapshot intact.
- `DiagnosticProtocol` implements the read-only version, snapshot, driver-state,
  and health-check selectors from `shared/abi/ProtocolAbi.h`. Its dispatch core
  validates every request and only copies immutable store data; no hardware or
  platform access occurs. A future KDK UserClient marshals checked structures
  into this core.
- `SupportedDevices` holds the project-owned device table. The RTX 2080 entries
  (`0x1e82`, `0x1e87`, `0x1e90`, TU104) carry exact source references and are
  marked not hardware-verified; unknown device IDs fail closed.
- The three hardware tools (`tools/`) parse a bounded CLI (`--iterations`,
  `--timeout-ms`, `--seed`, `--json`, `--help`), write a stable JSON result, and
  report `deferred` with `hardware_access: false` until a KDK IOKit transport
  exists.
- Kext compilation against the target KDK has not been attempted because no
  target macOS/KDK has been selected in this Linux workspace. The real
  IOKit-coupled sources compile only against the mock-only `kext/shim`
  (host/mock-tested), never against a KDK.

Do not add a matching personality, PCI ID, UserClient, BAR write, reset,
interrupt, DMA, firmware, GPU VM, FIFO, or engine operation without updating the
owning plan and its tests first.
