# Apple Silicon macOS NVIDIA Driver Research

This workspace contains a plan-driven research project for a headless NVIDIA
GPU driver stack on Apple Silicon macOS. The initial hardware target is one
Turing GPU connected through a Thunderbolt PCIe enclosure.

The project now has a minimal Gate A/B worktree and a host-tested portable core.
The real Kext IOKit-coupled sources compile against the mock-only IOKit shim
(`kext/shim`) for host/mock tests and now compile/link as an arm64e development
bundle against the matching macOS 26.5.2 KDK (`25F84`). The Kext has not been
signed, loaded, or hardware-tested. The `Info.plist` intentionally contains no
matching personality.

## Start Here

1. Read [`AGENTS.md`](AGENTS.md) before changing documentation or code.
2. Use the [`docs/` index](docs/README.md) for the current reading order,
   Gate A-K coverage, topic navigation, and document status.
3. Treat [`docs/00-scope-and-architecture.md`](docs/00-scope-and-architecture.md)
   as the current architecture baseline.

## Workspace Layout

| Path | Purpose |
| --- | --- |
| `docs/` | Project architecture and staged implementation plans |
| `kext/` | Disabled Gate A/B Kext skeleton, portable device logic, KDK adapter, and mock-only IOKit shim |
| `shared/` | Fixed-width kernel/user ABI declarations |
| `tests/` | Gate A/B host and mock tests |
| `tools/` | Hardware diagnostic entry points; currently deferred stubs |

The reference source trees (Linux Nouveau, Mesa NVK/NAK, NVIDIA open modules,
XNU, IOPCIFamily, envytools, ZLUDA) are not vendored in this workspace. Their
pinned commits and the exact files and symbols they contribute are recorded in
the [architecture source baseline](docs/00-scope-and-architecture.md#13-source-baseline)
and in the owning plan for each feature.

## Safety Status

- No document in this workspace authorizes arbitrary MMIO, DMA, firmware, or
  command submission.
- No hardware behavior is considered verified unless a target-machine result
  is recorded as hardware-confirmed or hardware-verified.
- Bus Master, mapping lifetime, interrupt drain, and shutdown ordering remain
  explicit Gate acceptance conditions.
- Missing evidence is a blocker, not an invitation to infer hardware behavior.
- The current Kext skeleton maps no BAR, changes no PCI command bit, prepares no
  DMA, configures no interrupt, and registers no public service.

## Host Tests

```text
cmake -S . -B build/host -DCMAKE_BUILD_TYPE=Debug
cmake --build build/host --parallel
ctest --test-dir build/host --output-on-failure
```

ASan and UBSan verification uses a separate build directory:

```text
cmake -S . -B build/sanitizers -DCMAKE_BUILD_TYPE=Debug \
  -DHUGEGPU_ENABLE_SANITIZERS=ON
cmake --build build/sanitizers --parallel
ctest --test-dir build/sanitizers --output-on-failure
```

The exact Kext load and hardware deferral record is in
[`docs/deferred-tests-gate-ab.md`](docs/deferred-tests-gate-ab.md).

## License

This project is licensed under the GNU General Public License version 2
(GPL-2.0-only). See [`LICENSE`](LICENSE). Every source file carries an SPDX
header. External reference sources and adapted logic are recorded in
[`PROVENANCE.md`](PROVENANCE.md).
