# CMeta 构建与依赖交接

## Slate 跨包依赖

CMeta 通过 `install.packageDeps` 导出 SaltsBase 包名和精确版本。
发布 SDK 与 SaltsBase 安装到不同的前缀。

升级到 Base 0.1.16 后，Windows LLVM-MinGW 的 C++ 测试若以
`0xc0000135` 退出，可读取 EXE 的导入表检查 `libc++.dll` 和
`libunwind.dll`。Base 的跨包导出把这两个文件的暂存交给消费者的
工具链。CMeta 在对应目标架构的 `runtimeBins` 中声明两者。

## 2026-12-02：原生测试导入 CNet 的 Slate SDK

- Base 0.1.14 的 Windows MSVC SDK 把库和运行时的路径写进 `pkg.json`。
  CNet 0.1.22 的手写声明使用 `bin/salts.dll`，导致构建在运行 CMeta
  测试前失败。CNet 0.1.26 与同一 Base 版本配套，并从上游包读取这些路径。
- CI 按固定发布提交构建 CNet，把 `cnet` 和 `salts_crypto` 安装到匹配的
  Base SDK 副本。两份包元数据从同一位置解析共享库，Slate 可以直接部署。
  CMeta 的 `cnet` 外部包仅在测试图中读取 CNet 安装产生的 `pkg.json`。
- Windows x64 MSVC 和 LLVM-MinGW 均通过完整的 `slate build` 和
  `slate test`，分别使用 `tests-msvc` 和 `tests` preset，各 123 个测试目标。
  两套工具链使用独立的 CNet 和 CMeta 构建目录。

## 2026-11-14：CMeta 0.1.7 候选升级至 SaltsBase 0.1.8

- **授权与范围**：用户明确要求升级 CMeta 至 Base 0.1.8。工作分支为
  `upgrade/base-0.1.8-20261114`，起点为 `f8aa79ea`；原工作区干净。
  本轮更改 CMeta 自身的源码版本和依赖选择，不改已发布 0.1.6 的安装配置或资产。
- **实现**：根项目及 vcpkg manifest 版本改为 0.1.7；`.env.example` 和忽略的
  本机 `.env` 选择 Base 0.1.8、vcpkg-cache 0.1.3。正式测试使用匹配的已发布
  CNet 0.1.12，必需查找从 `SaltsCore` 改为 `SaltsCNet`，沿用 `SALTSCORE_ROOT`。
  测试只链接共享 `Salts::CNet`，不查找未使用的静态 Crypto/GmSSL。
- **兼容性**：公开头文件、生产源码、ABI epoch/布局、所有权及错误语义未改。
  API 兼容性下限仍为 Base 0.1.4；本次选用的精确 SDK 为 0.1.8。
  生成和安装的 `CMetaConfig.cmake` 均要求 `SaltsBase 0.1.8 EXACT`，
  安装版本为 0.1.7，既有 `SameMinorVersion` 契约保持。
- **实际验证（Windows MSVC x64）**：加载本机 `.env` 的相关构建字段后执行：
  `./cmake/WithVs.cmd cmake --fresh --preset ci-msvc-release-user`，
  `./cmake/WithVs.cmd cmake --build --preset ci-msvc-release-user --parallel 3`，
  `./cmake/WithVs.cmd ctest --preset ci-msvc-release-user --output-on-failure --no-tests=error`，
  `./cmake/WithVs.cmd cmake --build --preset install-ci-msvc-release-user`。
  configure、完整 396 个 build steps、120/120 项正式 CTest 和安装全部通过。
  CTest 实测总时间 14.62 秒，未据此声明性能收益。
  日志及 JUnit 副本在忽略的 `build/base-0.1.8-upgrade/`。
  安装根为 `build/ci-msvc-release-user/stage`。
- **静态检查**：现有 workflow 的 actionlint、变更范围的 `git diff --check`
  通过；24 个 presets、CMakeOptions 和公共 CMake helper 的 SHA-256 不变。
  Base 白盒头文件来自干净的 `salts-base` v0.1.8 checkout，与已恢复 SDK 一致。
- **CI 与发布限制（MED）**：仅验证本机 MSVC x64；Linux/macOS/MinGW/Android、
  sanitizer 和十平台生产 CI 未运行。尚未提交、推送或发布 0.1.7。
  CI 变量需与合入同步设为 Base 0.1.8、CNet 0.1.12、
  `SALTS_CORE_REF=a29cea5465b5423e512cb63a17d5e76b84f2fdad`，cache 仍为 0.1.3；
  本轮未修改远端变量，以免先于源码变更影响其他分支。
- **Toad 边界**：仍遵守只消费已发布 SDK 的要求，未将其 `.env` 指向本地未发布
  0.1.7 候选。CHttp 0.1.0 的生产 CMeta 为 0.1.6；Toad 的入站检查按 CMeta
  已有 SameMinorVersion 允许明确选择同 minor 的新 patch，同时继续强制
  CMeta 发布清单与 Base 精确一致。真正切换及完整验证需等待 0.1.7 发布，
  并修复 Toad 当前冻结 presets 中已记录的无效引用。

## 2026-11-18: bounded asynchronous IOCP FLUSH

- IOCP now supports CFLOW_IO_NATIVE_FILE_FLUSH through one Windows thread-pool
  work object per backend. Existing request records are the bounded queue;
  round-robin selection serializes FlushFileBuffers outside the backend gate.
  Submit and the IOCP dispatcher remain free to progress unrelated I/O. No new
  dependency, public layout, CMake switch, or fallback was introduced.
- Native completion remains authoritative. Queued cancellation skips execution;
  running flush retains the borrowed handle until the Windows call returns.
  Native failure is preserved, including cancellation races. Successful native
  return with admitted cancellation yields CANCELLED. Backend shutdown seals
  admission, returns EBUSY for pending records, then fences work callback tails
  before destroy. Callers await write terminals before flush.
- .env initially pointed SALTS_BASE_SOURCE_ROOT at a newer master tree, causing
  the mandatory release-tree check to fail. Preserve that checkout; .env now
  selects build/upstream/salts-base-0.1.8, a detached exact v0.1.8 worktree.
  No configuration guard or alternate dependency source bypass was added.
- Loaded the existing nonsecret .env build fields and used cmake/WithVs.cmd:
  cmake --fresh --preset ci-msvc-release-user; cmake --build --preset
  ci-msvc-release-user --parallel 3; ctest --preset ci-msvc-release-user
  --output-on-failure; cmake --build --preset install-ci-msvc-release-user.
  Full build, 120/120 CTest (18.20 s), and installation passed. Formal native
  cases cover write/flush/read, retained full capacity, exact-once cancellation
  and operation release, and ERROR_ACCESS_DENIED. Evidence: build/async-flush.
  Other-platform producer CI is qualified separately before SDK publication.
- Pass CTest regexes without shell metacharacters through WithVs.cmd; its %*
  forwarding leaves unquoted pipes to cmd parsing. -R cflow_io_ selects the
  seven formal adjacent tests without introducing a separate validation target.
# Slate 0.1.20 迁移验证

- Windows x64 使用已配置的 SaltsBase 0.1.8 与对应 ABI 的 CNet 测试 SDK。
  `ctest --test-dir build/cmake-slate-baseline --show-only=json-v1` 和
  `slate test --preset tests-msvc --compiler msvc --list` 的 122 个名称逐项一致。
  MSVC 的 `tests-msvc` 与 LLVM-MinGW 的 `tests` 各通过 122 项测试。
- `slate install --preset release-msvc --compiler msvc --components dev` 安装的
  163 个头文件及静态库路径与现有 CMake 安装树一致。Windows ARM64 使用
  SaltsBase 0.1.11 与 LLVM-MinGW 完成交叉构建，七个静态库均含 ARM64 对象。
- MSVC `benchmarks-msvc` 构建了 11 个 benchmark，6 个已注册的 benchmark
  全部通过。`examples-msvc` 的 3 个示例全部通过。
- Slate 的链接遍历在共享库边界停止。CSTL 跨 DLL 元数据测试直接依赖
  `cmeta_cstl`，从而分别向测试进程与 fixture DLL 链入所需的静态实现。
  Windows 插件搜索测试使用独立应用目录，使注册目录用例确实依赖
  `AddDllDirectory`。GNU 驱动对外部 Base 头文件沿用 CMake 的 `-isystem`
  语义，项目自己的严格诊断仍适用。
- Slate 0.1.20 的 `exportTarget` 要求静态库的依赖文件映射到同一安装树。
  正式 SDK 继续由原发布流程维护独立 SaltsBase 依赖和 `CMeta::` 目标。
- CMeta 通过 `slates/LinkOptions.json` 中的 `cmeta_executable_link_options`
  集中维护原 CMake preset 的 MSVC 可执行文件 `/guard:cf` 链接参数。
  可执行目标用 `private.deps` 引入该配置，链接命令由 Slate 内置模板生成。
  对比 `release-msvc`、`tests-msvc`、`benchmarks-msvc` 和 `examples-msvc`
  生成的参数，136 条可执行文件链接命令保留该参数，40 条库命令一致。
  Slate 0.1.20 的 MSVC 测试、benchmark 和示例分别通过 122、6 和 3 项，
  LLVM-MinGW 的 `tests` 构建图没有 `/guard:cf`。

## 2026-12-01 Slate SDK 与 CI 迁移

- Slate 0.1.21 在安装 `dev` 组件时解析静态库的完整链接依赖。
  遇到 `SDK export has no install mapping` 时，为 CMeta 导出目标声明其公开
  include 根目录和所需的 SaltsBase 链接库。映射需要覆盖实际 include 根目录。
  CFlow 内部头文件归 `src/cflow/`，退役的 native thunk 头文件归
  `cmeta/native/include/`。
- 在 Base 预构建目标上直接声明 `install` 会额外生成以 CMeta 版本号发布的
  Base 包元数据。把安装映射放在使用这些文件的 CMeta 目标上。生成的九个
  CMeta 包引用同一前缀内的 Base 头文件、链接库和运行时。SDK 消费方式见
  [安装说明](README.md#install-and-consume-the-sdk)。
- CI 通过 `.github/ci/build-cnet-sdk.ps1` 构建固定提交的 CNet 测试依赖。
  该脚本向临时 checkout 增加父构建所需的 MSVC 或 TSan preset 选项，
  并用上游构建产物及公开头文件组装测试用 SDK。Slate CI 发布产物由
  `slate install --components runtime,dev` 和 `slate fs pack` 生成。
- 用发布版 Slate 0.1.21 与 SaltsBase 0.1.11 验证 Windows x64 MSVC 和
  LLVM-MinGW。两套完整构建与 `slate test` 各通过 123 项。Windows
  LLVM-MinGW ARM64 完成 SDK 交叉构建。三套归档解压后均包含九个包清单、
  七个 CMeta 静态库和 153 个 CMeta 头文件。SaltsUtils 的 `data_bind`
  目标成功链接解压后的 MSVC SDK。
- MSVC 的 `benchmarks-msvc` 和 `examples-msvc` 分别通过 7 项和 3 项。
  CI 矩阵包含 Linux、macOS、Android 和 Windows ARM64 MSVC，本次未执行这些作业。

### 0.1.13 发布验证的工具链要求

- [首轮 Slate CI](https://github.com/qigao/cmeta/actions/runs/46680773800) 中，
  Linux 和 macOS 在构建 CNet 测试 SDK 时失败。Slate 0.1.21 将归档参数放入
  响应文件，Linux runner 的 `gcc-ar` 和 macOS 的系统 `ar` 拒绝该调用。
  两个项目的原生 POSIX 图明确选用 `llvm-ar`。Linux CI 安装 `llvm`，
  macOS CI 将 Homebrew 的 `llvm-ar` 放入 `PATH`，继续用 Apple Clang 编译。
- Windows ARM64 MSVC 在 CNet 的 `reed` 目标编译 SIMDe 时找不到 C11
  atomic fence 声明。该目标的 CI 编译参数补充 `/FIstdatomic.h`。
- [第二轮 Slate CI](https://github.com/qigao/cmeta/actions/runs/46684053759)
  验证了归档器和 ARM64 修复。TSan 作业的进程级 `LD_LIBRARY_PATH` 使 Slate
  加载了带 TSan 插桩的测试版 `libsalts.so`，因此 `slate doctor` 无法启动。
  移除 POSIX 工作流的库搜索路径后，ACE 和 CMeta 的两个 CNet 测试显示
  `libsalts_crypto.so` 缺失。把 Crypto 动态库加入共享 `salts_cnet` 依赖的
  `runtimeBins`，由 Slate 为 ACE、CMeta 和 CFlow 的测试部署实际依赖。
  完整验证使用 `native-sdk-release.yml` 的十二项矩阵。

## Importing the SaltsBase SDK manifests

The SaltsBase 0.1.14 TinyTest package carries the current archive name.
Slate imports the Core, NativeIO, Coroutine and TinyTest manifests and
stages their link inputs when installing the CMeta SDK. LLVM-MinGW runtime
files come from the same Base SDK, which gives each staged DLL one source.
The CFlow half-sync test includes the owning thread header for `sleep_ms`.

On Windows LLVM-MinGW x64, the product SDK installed with Slate 0.1.21 and
the formal `tests` preset passed all 123 suites with the matched CNet SDK.
The MSVC x64 product SDK also installed all nine CMeta package manifests.

## SaltsBase 0.1.17 SDK migration

- [The first upgrade run](https://github.com/qigao/cmeta/actions/runs/47097574986)
  rejected the SaltsCNet 0.1.29 package with Slate 0.1.24. Use the current
  package provider and Slate 0.1.26 for that release.
- Base 0.1.17 exports coroutine functions in `salts` under `<coro/...>`.
  Its Leader/Followers pool copies task descriptors and borrows payloads
  through finalization. CFlow selects one claim per worker to preserve the
  existing queued capacity and reads pending work from the pool snapshot.
- [CFlow's cancellation test](https://github.com/qigao/cmeta/actions/runs/47098635456)
  caught the difference between physical queue depth and work still settling.
  Derive CFlow's queued and cancelled counts from the same Base snapshot so
  cancellation remains observable through finalization.
