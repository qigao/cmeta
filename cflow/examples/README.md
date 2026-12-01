# CFlow native I/O examples

These examples exercise the public bounded native I/O contracts with real host
resources. They are small lifecycle references, not production protocol,
copying, process-management, or benchmarking frameworks.

- `cflow_native_socket_example.c` sends and receives one byte over a loopback
  TCP pair through IOCP on Windows and the explicit poll backend on POSIX.
- `cflow_native_pipe_example.c` transfers one byte through an overlapped named
  pipe pair on Windows and a nonblocking anonymous pipe on POSIX.
- `cflow_native_file_example.c` writes and reads at an explicit offset through
  IOCP on Windows or io_uring on Linux.

All examples use capacity two, bounded driver steps, and a five-second terminal
deadline. They return 77 when the requested native capability is not declared or
cannot be initialized under the host kernel or policy. The Slate example
runner reports the unavailable capability and accepts exit 77.

## Build and run

Run the native I/O examples through the Slate `example` label:

```powershell
slate test --preset examples-msvc --compiler msvc --label example
```

```sh
slate test --preset examples --compiler clang --label example
```

On macOS the `examples` preset with `--compiler clang` runs socket and pipe
examples through explicit poll. The regular-file example reports the
unavailable backend and exits 77.

## Lifecycle and ownership

The socket and typed-pipe examples make the raw Actor assembly visible:

```text
backend init -> manual Executor init -> I/O Actor init
             -> bounded submit -> drive Executor and Actor
             -> terminal callback -> acknowledge -> release exactly once
             -> close caller-owned handle -> forget backend identity
             -> close and drain Actor -> destroy Actor/backend/Executor
```

The caller owns each handle and buffer through terminal callback return. A
successful submit owns one Actor request until one terminal completion is
acknowledged. The examples require `accepted == acknowledged`, zero active
requests, and one release per operation before closing resources. Once an
endpoint is quiescent, its caller closes it before asking the backend to forget
the retained native identity.

The file example uses the owning `cflow_io_file` facade:

```text
open facade -> bounded write/read-at -> drive -> terminal callbacks
            -> facade acknowledgement and slot release
            -> close -> drain to quiescence -> destroy -> remove temp file
```

It requires two accepted and acknowledged operations, zero active requests, and
zero facade operation slots before close. `destroy` owns the final handle close,
backend identity forget, and execution teardown.

## Host and backend capability evidence

“Example” means the public program runs on that host. “Contract test” means the
platform-specific test exercises the backend directly. A dash is an explicit
unsupported contract, not missing fallback work.

| Host/backend | Socket | Typed byte pipe | Regular file | Hosted evidence |
|---|---|---|---|---|
| Windows / IOCP | Example and contract test | Example and contract test using overlapped named pipes | Example and contract tests for `READ_AT`/`WRITE_AT`; flush is unsupported | Windows release job and full CTest |
| Linux / epoll | Contract test | Contract test with nonblocking descriptors | — | Linux release and ASan lifecycle jobs |
| Linux / poll | Example and contract test | Example and contract test | — | Linux release and ASan lifecycle jobs |
| Linux / io_uring | Contract test when execution initialization is permitted | Contract test when execution initialization is permitted | Example and contract test when execution initialization is permitted, including native flush coverage in the contract test | Linux release and ASan lifecycle jobs; unavailable kernel/policy is reported without fallback |
| macOS / kqueue | Contract test | Contract test with nonblocking descriptors | — | macOS 15 release job |
| macOS / poll | Example and contract test | Example and contract test | — | macOS 15 release job |

Named-pipe/FIFO rendezvous remains the separate `cflow_io_pipe` control plane.
`cflow_io_pipe_test` covers Windows named-pipe accept/connect and POSIX FIFO
open. The data examples intentionally start from already connected endpoints.

## Resource and failure evidence

| Invariant or failure | Public observation | Authoritative coverage |
|---|---|---|
| Bounded admission and slot reuse | submit result plus fixed request/operation capacity | `cflow_io_native_test`, `cflow_io_file_test`, and the capacity-two examples |
| Exactly-once terminal settle | completion count, acknowledgement count, and release callback count | all three examples and native/file/pipe contract tests |
| Cancellation is authoritative | cancel requests do not reclaim until the native terminal result is observed | `cflow_io_native_test`, `cflow_io_file_test`, and `cflow_io_pipe_test` |
| Close stops admission and drains | quiescence plus zero active requests/slots before destroy | all three examples and facade tests |
| Retained identities are bounded and forgotten | successful `forget_socket`, `forget_pipe`, or facade-owned file forget after handle close | native identity capacity/scope tests and socket/pipe examples |
| Init and malformed-input failure publish no partial object | null/unpublished facade and unchanged output checks | `cflow_io_file_init_failure_test` and native validation tests |
| Heap lifetime safety on Linux | AddressSanitizer executes examples plus native, facade, pipe-control, and minicoro lifecycle tests | Linux ASan lifecycle job |

These checks establish bounded ownership and cleanup behavior. They are not
throughput or latency measurements, so this document makes no performance claim.
