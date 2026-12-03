# CMeta

[![CI](https://github.com/qigao/cmeta/actions/workflows/native-sdk-release.yml/badge.svg?branch=master)](https://github.com/qigao/cmeta/actions/workflows/native-sdk-release.yml)
[![License: Apache 2.0](https://img.shields.io/badge/License-Apache_2.0-blue.svg)](LICENSE)

**Reflection, component composition and structured execution in C11 and C++17.**

## Features and modules

| Module | Responsibility |
| --- | --- |
| [CMeta](cmeta/) | Type identity, reflection, callable ABI and object/data contracts |
| [ACE](ace/README.md) | Component configuration and service lifecycle |
| [Plugin](plugin/) | Loading, ABI admission, registries and leases |
| [CFlow](cflow/) | Typed graphs, streams, actors and reactive execution |
| [CSTL](cstl/) | Typed containers and stream integration |
| [TinyMock](tinymock/README.md) | Reflected mocks using Base TinyTest |

## Quick start

```sh
git clone https://github.com/qigao/cmeta.git
cd cmeta
```

Start with [.env.example](.env.example) and restore matching upstream SDKs.
Use [Slate and Ninja](#build-and-test-with-slate) to build or test the source.
See [Install and consume the SDK](#install-and-consume-the-sdk) for downstream use.

## Salts ecosystem

- [SaltsBase](https://github.com/qigao/salts-base): native primitives, NativeIO, parsers and foundational utilities.
- [CMeta](https://github.com/qigao/cmeta): reflection, components, CFlow and containers.
- [Salts CNet](https://github.com/qigao/salts-cnet): networking, TLS/DTLS and cryptography.
- [SaltsUtils](https://github.com/qigao/salts-utils): templates, IDL/Schema, DataBind and language bindings.

## Upstream dependency versions

This checkout selects SaltsBase 0.1.14 and vcpkg-cache 0.1.9. The Slate
project imports the installed Base package manifests.
The formal native test graph imports the SaltsCNet 0.1.26 package manifest.
Use a CNet SDK built against the same Base SDK. Production targets use
SaltsBase, with an API compatibility floor of Base 0.1.4.

The published CMeta 0.1.13 SDK used Base 0.1.11. Build downstream
hosts and provider DSOs against the same SDK. SDK publication requires
qualification of the complete CI matrix.

Select the upstream SDK release through `VCPKG_CACHE_VERSION` in the parent
environment (for example, by loading the local `.env`). Use the same version
for the `VCPKG_CACHE_REPOSITORY_ROOT` checkout. Values contain the version
without the `v` prefix; missing variables fail rather than choosing `latest`.
The shared `resolve-release` entry point is required (not present in v0.1.2).

The per-triplet files in `slates/dependencies/` are release descriptors. Their
historical `.lock.json` suffix is retained; `source.kind=github-release`
distinguishes them from generated literal URL/hash locks. Resolve the selected
release into the build directory before restoring it:

```sh
python "$VCPKG_CACHE_REPOSITORY_ROOT/scripts/restore-native-dependency.py" resolve-release \
  "slates/dependencies/$VCPKG_TARGET_TRIPLET.lock.json" \
  --output-lock "build/dependencies/$VCPKG_TARGET_TRIPLET.lock.json"
python "$VCPKG_CACHE_REPOSITORY_ROOT/scripts/restore-native-dependency.py" locked \
  "build/dependencies/$VCPKG_TARGET_TRIPLET.lock.json" \
  --destination "build/dependencies/$VCPKG_TARGET_TRIPLET-$VCPKG_CACHE_VERSION" \
  --payload vcpkg_installed
```

Set `VCPKG_INSTALLED_DIR` to the reported root when building the CNet test
SDK from source. CNet's Slate graph resolves c-ares and SIMDe through the
vcpkg provider for its target triplet. CMeta tests consume the resulting
`share/slate/cnet/pkg.json`, including its link and runtime requirements.
The resolver requires the published asset's SHA-256 digest.
Restoration verifies the downloaded bytes and installs each version under
its own prefix. CMeta's Slate build expects the Base SDK at
`SALTS_BASE_ROOT`.

CI resolves the inputs once, then distributes generated locks and verified
archives to the matrix jobs. For 0.1.13, PR and master CI pin
`SALTS_BASE_VERSION=0.1.14`, `VCPKG_CACHE_VERSION=0.1.9`,
`SALTS_CORE_VERSION=0.1.26` and
`SALTS_CORE_REF=1fe5e6403ff78f272691d50a1d4e9d42e3b37340` (the published
CNet 0.1.26 source). Manual dispatch can explicitly choose another matched
set. Release qualification uses the pinned set.

This keeps consumer version policy in the environment, asset digests in the
upstream release, and generated restore locks in build inputs. Updating a
release no longer requires editing a digest table for every platform. SDK
manifests, compiler/ABI selection and product tests remain mandatory. To roll
back, choose the previous exact release and restore into its own directory.


This repository owns CMeta reflection and metadata, ACE component/service
composition, Plugin lifecycle, CFlow execution and CSTL containers. The local
checkout is `cmeta/` (formerly `salts/`). Native primitives, parsers, coroutines
and I/O belong to [SaltsBase](https://github.com/qigao/salts-base); networking
and TLS belong to [Salts CNet](https://github.com/qigao/salts-cnet).

## Targets and dependency ownership

| Capability | Slate SDK package |
| --- | --- |
| Reflection and metadata | `cmeta_cmeta` |
| Provider declarations | `cmeta_provider` |
| Component and service lifecycle | `cmeta_ace` |
| Plugin ABI | `cmeta_plugin_abi` |
| Plugin runtime | `cmeta_plugin` |
| CFlow | `cmeta_cflow` |
| CSTL | `cmeta_cstl` |
| CSTL Stream | `cmeta_cstl_stream` |
| TinyMock | `tinymock` |

Production imports Core, NativeIO, Coroutine and TinyTest from SaltsBase.
Former Platform/Concurrency targets are
consolidated into Core. CFlow uses the public `threadpool_is_current()` to
check callback identity before joining a pool. Base retains the sole authority;
there is no private declaration or duplicate thread-local state in CFlow.
Base 0.1.4 or newer is required.

CMeta owns its existing fast-key implementation used by tracing and fault
controls. Native UUID storage follows Base's `uuid_t` byte array; CMeta retains
its stable `salts.uuid` metadata identity and 16-byte value layout.

## Build and test with Slate

Install [Slate 0.1.21](https://github.com/qigao/slates-build/releases/tag/v0.1.21)
or later and Ninja. Slate reads the project's `.env` and
uses values from the invoking environment when supplied. Set `SALTS_BASE_ROOT`
to the installed SDK for the selected compiler and architecture. Product builds
require the Base SDK. For tests, copy the matching Base SDK to a separate
prefix and install CNet's `cnet` and `salts_crypto` targets there with
`--components runtime,dev`. Point `SALTS_BASE_ROOT` and `SALTSCORE_ROOT` to this
prefix so both packages resolve shared runtime files to the same path. Tests
also require Python, Git and `SALTS_BASE_SOURCE_ROOT` pointing to the Git
checkout at `v${SALTS_BASE_VERSION}` for the readiness test.

On Windows with MSVC, set `VSDEVCMD_BAT` and run:

```sh
slate doctor --preset tests-msvc --compiler msvc
slate build --preset tests-msvc --compiler msvc
slate test --preset tests-msvc --compiler msvc
```

With LLVM-MinGW, set `LLVM_MINGW_ROOT` and use `--compiler llvm-mingw` with
`tests` or `release`. The native Windows ARM64 MSVC CI profile uses
`tests-msvc-arm64`. On Linux use `--compiler clang` or `--compiler gcc`
with the corresponding Base SDK. On macOS use `--compiler clang`.
Both platforms require `llvm-ar` on `PATH` for Slate's archive response files.
`--platform` selects a configured target. Android requires
`ANDROID_NDK_TOOLCHAIN_DIR` pointing to the NDK LLVM toolchain for the host.

`benchmarks` and `examples` select their module-owned targets, and `slate test`
can list them with `--list` or run them with `--label benchmark` and
`--label example`. Use `benchmarks-msvc` and `examples-msvc` for MSVC. Linux
sanitizer presets `asan-ubsan` and `tsan` require compatible SDKs.

CFlow readiness fault injection requires `SALTS_BASE_SOURCE_ROOT` at the
selected Base release. The test checks the source and release Git trees and
rejects modified readiness headers. Installed NativeIO owns runtime state.
Fake backends and contract fixtures live in `cflow/tests/`.

## Install and consume the SDK

For a Windows LLVM-MinGW x64 product SDK, point `SALTS_BASE_ROOT` to the
matching Base SDK and run:

```sh
slate install --preset release --platform windows-x64 --compiler llvm-mingw \
  --components runtime,dev --prefix out/cmeta-sdk
```

The installation stages public headers, static libraries, and metadata in
`share/slate/<target>/pkg.json` and `lib/pkgconfig/`. Slate 0.1.21 resolves
static SDK dependencies within the install prefix. The archive therefore
includes the selected SaltsBase headers, the libraries used by CMeta, the
Base runtime, and the license files. Use one matching SDK prefix when a
downstream build also imports SaltsBase directly so that the link and runtime
paths refer to the same Base artifacts.

Set `CMETA_ROOT` to the extracted prefix. A downstream `slate.json` can import
the ACE and provider packages directly:

```json
{
  "env": ["CMETA_ROOT"],
  "libraries": [
    "${envPath:CMETA_ROOT}/share/slate/cmeta_ace/pkg.json",
    "${envPath:CMETA_ROOT}/share/slate/cmeta_provider/pkg.json"
  ]
}
```

Use `cmeta_ace` in the host target's `private.deps` and `cmeta_provider` in the
provider target's `private.deps`. Consumers using `find_package(CMeta)` can
pin the previous CMeta SDK and its matching SaltsBase release while migrating.

Configurator and ServiceHost retain native ABI epoch 2.0, Provider contract v2
and Configurator binding v2. Rebuild hosts, generated bindings and provider
DSOs against one matching SDK. See [ACE lifecycle rules](ace/README.md).

The historical immutable `v0.1.003` tag denotes the earlier monorepo SDK. This
migration does not move or republish it; the split SDK requires its own release
qualification.

## CI qualification

CMeta 0.1.12 includes the monotonic delayed owner-only CFlow Scheduler.
It uses the existing Owner Executor's sole ready queue and bounded timer
admission, with explicit next deadline and owner-affine cancellation. The
existing owner Scheduler test now also drives a real Timer Publisher WAIT
through that production clock and queue, including rearm and disarm.
See [CFlow scheduling](cflow/README.md). A native ORM/Wasm composition gate
still requires the released, matched SDKs; this test is not a database test.

CI downloads and verifies the selected Base/cache releases once, then passes
the same locked blobs and infrastructure snapshot to twelve Base profiles.
Windows x64 and ARM64 use MSVC and LLVM-MinGW, Linux x64 and ARM64 use Clang and
GCC, macOS ARM64 uses Clang, and Android x64 and ARM64 use the NDK. Linux x64
also has a Clang TSan profile. ASan/UBSan presets remain available for explicit runs.

`SALTS_CORE_REF` pins the source commit for the CNet test SDK. CI verifies
the release tag resolves to that commit, builds the complete CNet product
graph with Slate and installs the CNet test SDK into a copy of the verified
Base SDK. Base source supplies the
white-box test headers. Native jobs build and run the complete Slate test
graph. Android jobs cross-build and install the product SDK. CI uploads the
SDK TAR with its input manifest, plus Ninja and test diagnostics.

## Optional CNet policy adapter

`<cmeta/cnet_policy.h>` composes the new CNet resource/policy contracts without
introducing a CMeta dependency into SaltsCore. This adapter requires the
current split SaltsCore SDK; the historical 0.1.002 release
does not contain these declarations. Build and test against that SDK's
installed prefix before qualifying a combined release.

The adapter provides read-only descriptors for `cnet_send_limits`,
`cnet_send_usage`, `cnet_backoff_input` and `cnet_pool_snapshot`. They support
inspection through the normal CMeta Data/Object APIs and grant no construction
or mutation authority over live I/O owners. Native policy callbacks and
providers remain explicit typed bindings supplied by the host.

For a caller-owned canonical slice, arm a cleanup obligation and bind it to
the existing C++ scope (C callers use `cmeta_with_cleanups`):

```cpp
cmeta_cleanup obligation = CMETA_CLEANUP_INIT;
if (cmeta_cnet_slice_cleanup(&obligation, &owned_slice) != CMETA_OK) {
    // Handle the error; the caller still owns the slice.
    return;
}
cmeta::cleanup_scope guard(obligation);
// Submit through CNet. Successful admission retains its own reference.
// Leaving this scope, including by exception, releases only owned_slice.
```

Keep the slice and cleanup record address-stable until scope exit. The buffer
adapter similarly accepts a `mem_buffer_t **` and clears the caller's slot on
release. Neither helper drives I/O nor destroys a pool. Explicitly stop, drain
and destroy CNet/Manager/Pool owners and handle their errors; these fallible
operations are not hidden in lexical cleanup.

The original `salts.native.cmeta_data_temp` and `salts.native.owner_cpp17`
tests cover descriptor inspection, error-return cleanup and exception unwind.

## Contributing

Open an issue for bugs or design proposals. Keep pull requests focused and
include reproduction steps and relevant Slate test results. Follow
[AGENTS.md](AGENTS.md), keep tests with their owning module, and update API
documentation when behavior changes.

## License

First-party code is licensed under [Apache 2.0](LICENSE). Third-party code
retains its upstream licenses; see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
