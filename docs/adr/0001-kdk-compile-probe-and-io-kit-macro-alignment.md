# ADR 0001: KDK Compile Probe and IOKit Macro Alignment

Status: accepted on 2026-08-11

## Context

`docs/05-kdk-configuration-and-platform-bringup.md` originally deferred the
first real KDK build of the Gate A/B Kext until a target macOS host and matching
KDK were available. On 2026-08-11, the active target was moved to the current
host: macOS 26.5.2 build `25F84`, with matching KDK installed at
`/Library/Developer/KDKs/KDK_26.5.2_25F84.kdk` and SHA256 verified. The prior
KDK `26.0_25A353` remains installed as a historical/reproducibility record.

The next planned step is a `compiled`-only KDK build probe against the real
IOKit headers in `MacOSX26.5.sdk/System/Library/Frameworks/Kernel.framework`
(the KDK adds private SPTM headers and kernel binaries; the public
Kernel.framework/Headers come from the SDK).

## Conflict with the Plan

The plan (`docs/05` Section 8) states that `NvidiaGpuService` is "wired into"
`KextStartupPlatform` and that the adapter is implemented in
`kext/platform/KextStartupPlatform.*`. The host/mock build (target
`hugegpu_kext_shimmed`) compiles against the mock-only shim `kext/shim` and
passes 23/23 tests. The first real-IOKit compile probe against the SDK
Kernel.framework/Headers fails with three categories of errors that the shim
does not surface:

1. `IOPCIDevice` is marked `__kpi_deprecated("Use PCIDriverKit")` in
   `IOKit/pci/IOPCIDevice.h:368`. Every use of `IOPCIDevice` triggers
   `-Wdeprecated-declarations`. The project intentionally builds a kext, not
   a DriverKit extension, so this deprecation is accepted as a recorded KDK
   exception (see Section 4 below).

2. The real `OSDeclareDefaultStructors(className)` macro
   (`libkern/c++/OSMetaClass.h:1776`) declares the default constructor
   `className(void);`. The shim's version
   (`kext/shim/libkern/OSObject.h:50`) only declares the nested `MetaClass`
   and does not declare the default constructor. The project header
   `kext/NvidiaGpuService.h:17` therefore re-declares `NvidiaGpuService();`
   explicitly. The shim accepts this; the real headers reject it as a
   duplicate declaration.

3. The real `OSDefineMetaClass(className, superclassName)` macro
   (`libkern/c++/OSMetaClass.h:2074`) defines the primary constructor
   `className::className(const OSMetaClass *)` with body
   `: superclassName(meta) { }`. The shim's version
   (`kext/shim/libkern/OSObject.h:61`) only defines the `gMetaClass` static
   and emits no primary constructor. The project members `platform_`
   (`KextStartupPlatform`) and `controller_` (`StartupController`) have no
   default constructors because `StartupController::platform_` is a C++
   reference (`StartupPlatform &platform_`) and `KextStartupPlatform::service_`
   requires a `NvidiaGpuService *` argument. The macro-generated primary
   ctor therefore cannot default-construct these members, and the real build
   fails with "must explicitly initialize the member which does not have a
   default constructor".

The shim is a compile/link stand-in, but it is permissive: it does not enforce
the real IOKit macro semantics. As a result, the host/mock build does not
catch incompatibilities between the project code and the real IOKit macro
expansion. This is an evidence gap, not a cosmetic difference.

## Decision

1. Align the shim's `OSDeclareDefaultStructors`, `OSDefineMetaClass`, and
   `OSDefineMetaClassAndStructors` macros with the real
   `libkern/c++/OSMetaClass.h` shapes so that the host/mock build and the
   real KDK build enforce the same constraints. The shim remains a
   project-written, mock-only stand-in; it does not copy Apple headers, but
   its macro expansion must match the real macro expansion for code that is
   intended to compile against both.

2. Refactor `StartupController` and `KextStartupPlatform` to be
   default-constructible:
   - Replace `StartupPlatform &platform_` (reference) with
     `StartupPlatform *platform_ = nullptr;` (pointer).
   - Add `StartupController() = default;` and a `setPlatform(...)` setter.
   - Add `KextStartupPlatform() = default;` and a `setService(...)` setter.
   - Keep the existing explicit constructors for direct-construction sites
     that still benefit from them (tests, host build).

3. Refactor `NvidiaGpuService` to use the standard IOKit macro form:
   - Replace `OSDefineMetaClass` + manual `MetaClass::alloc()` + manual
     default-ctor definitions with `OSDefineMetaClassAndStructors`.
   - Remove the explicit `NvidiaGpuService();` declaration from the header
     (the macro declares it).
   - Move `platform_.setService(this)` and `controller_.setPlatform(platform_)`
     from the constructor member-initializer list into `start()`, after the
     provider is captured. This matches the IOKit two-phase
     construct-then-start idiom and removes the need for custom constructor
     member initializers that the macro-generated primary ctor cannot
     reproduce.

4. Accept the `IOPCIDevice` deprecation as a recorded KDK exception. The
   project intentionally builds a kext that uses `IOPCIDevice` for low-level
   PCI access; DriverKit is a separate architecture outside the current plan
   scope (`docs/00` Section 3 non-goals). The KDK build passes
   `-Wno-deprecated-declarations` for the IOKit-coupled sources only; this
   is documented in `docs/05` Section 9 and recorded in the ADR. The
   deprecation does not affect the shim build because the shim's
   `IOPCIDevice` declaration does not carry the `__kpi_deprecated` attribute.

5. Add a CMake option `HUGEGPU_BUILD_KEXT_KDK_PROBE` (default `OFF`) that,
   when enabled on a macOS host with the selected SDK and KDK installed,
   compiles the real IOKit-coupled kext sources for arm64 against the real
   Kernel.framework/Headers. The result is reported as `compiled` only;
   no link, load, or runtime claim is implied. The target does not produce a
   loadable kext bundle and does not run any host/mock tests.

6. Record the exact host/KDK match and the remaining signing/load gap in
   `docs/05` Section 1, Section 4, Section 12, and Section 13. The active
   KDK probe advances the project from `host/mock-tested` to `compiled` and
   linked bundle output, but does not authorize staging or loading.

## Migration and Rollback

Migration (this change):

- Update `kext/shim/libkern/OSObject.h` macro definitions to match real
  IOKit macro expansion (declare default ctor; define primary ctor,
  destructor, `metaClass`/`superClass` statics, `getMetaClass()`,
  `MetaClass::alloc()`, and the default ctor body for AndStructors).
- Change `StartupController::platform_` from reference to pointer.
- Add `StartupController() = default` and `setPlatform(StartupPlatform*)`.
- Add `KextStartupPlatform() = default` and `setService(NvidiaGpuService*)`.
- Update `NvidiaGpuService` to use `OSDefineMetaClassAndStructors` and move
  member initialization to `start()`.
- Add CMake option `HUGEGPU_BUILD_KEXT_KDK_PROBE` with the SDK+KDK include
  paths and `-Wno-deprecated-declarations`.
- Update `tests/mock/*` to use the new `setPlatform`/`setService` setters
  where they currently rely on the explicit constructor form.
- Update `docs/05` Section 9 with the IOPCIDevice deprecation exception and
  the macro-alignment note.
- Update `docs/06-kext-host-decoupling-and-shim.md` to record the shim macro
  alignment with real IOKit.

Rollback: revert the source, shim, CMake, and doc changes in this change.
The host/mock build returns to its prior state (shim permissive, manual
`OSDefineMetaClass` + manual ctor definitions, reference member). The KDK
probe target disappears. No hardware state is affected because the change
does not touch any MMIO, DMA, interrupt, firmware, GPU VM, FIFO, or engine
code path; it only changes C++ class shape and IOKit macro usage.

## Consequences

- The host/mock build (`hugegpu_kext_shimmed`) and the KDK probe build
  enforce the same IOKit macro semantics. Future divergences between the
  project code and the real IOKit macros surface in the host/mock build,
  not only in the KDK build.
- `StartupController` no longer holds a reference to `StartupPlatform`; it
  holds a pointer that must be set via `setPlatform(...)` before `start()`
  is called. The controller's existing `start()` preconditions
  (`StartupController.cpp`) already check readiness; the pointer-null check
  is added there.
- The KDK probe target's result is `compiled` only. It does not satisfy
  `docs/05` Section 11 acceptance because no matching host exists. The
  evidence gap "behavior of the selected KDK for each item in Section 9"
  (`docs/05` Section 13) is partially closed (compile-time behavior is
  observed) but the per-item runtime behavior remains open until a matching
  host is available.
- The IOPCIDevice deprecation does not block the project because the
  project is kext-only and does not target DriverKit. If a future macOS
  release removes `IOPCIDevice` from the kext KPI, this ADR must be
  revisited and the project must either migrate to DriverKit (out of current
  scope) or pin to the last KDK that ships `IOPCIDevice`.

## Evidence

- `libkern/c++/OSMetaClass.h:1729-1774` (`OSDeclareCommonStructors` and
  `_OSDeclareDefaultStructors` — declares the default ctor).
- `libkern/c++/OSMetaClass.h:1891-1904` (`OSDefineMetaClassWithInit` —
  defines the primary ctor body `: superclassName(meta) { }`).
- `libkern/c++/OSMetaClass.h:1941-1945` (`OSDefineBasicStructors` — defines
  the default ctor body that calls `superclassName(&gMetaClass)` and
  `instanceConstructed()`).
- `libkern/c++/OSMetaClass.h:2074-2077` (`OSDefineMetaClass` composition).
- `libkern/c++/OSMetaClass.h:2099-2101` (`OSDefineMetaClassAndStructors`
  composition).
- `IOKit/pci/IOPCIDevice.h:368` (`__kpi_deprecated("Use PCIDriverKit")`).
- `IOKit/pci/IOPCIDevice.h:574` (`setBusMasterEnable` deprecated in favor
  of `setBusLeadEnable`).
- `libkern/c++/OSPtr.h:106-108` (`OSPtr<T> = T*` when
  `IOKIT_ENABLE_SHARED_PTR` is not defined; smart-pointer concerns are a
  non-issue).
- `IOKit/pci/IOPCIFamilyDefinitions.h:142-143` (`kIOPCIConfigurationOffsetCommand = 0x04`,
  `kIOPCIConfigurationOffsetStatus = 0x06`).
