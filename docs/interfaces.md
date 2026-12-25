# The interfaces, and who implements them

Declarations, and no definitions: every function is supplied by an implementation package.

| Module | Interface | Class |
| --- | --- | --- |
| `openkal.types` | machine word, error values, a handle of any kind, an endpoint | -- |
| `openkal.version` | what the implementation provides: version, interfaces, their properties | every |
| `openkal.abort` | termination | core |
| `openkal.stream` | byte streams, and the stream of any resource | core |
| `openkal.memory` | allocation, and the environment's granularity | core |
| `openkal.env` | the parameters a program receives at inception | optional |
| `openkal.time` | monotonic and wall time | optional |
| `openkal.fs` | directories and files, relative throughout; a file with no name | optional |
| `openkal.process` | starting a program, its unit, waiting for it | optional |
| `openkal.task` | execution contexts, and the primitive they are built upon | optional |
| `openkal.random` | unpredictable bytes | optional |
| `openkal.exec` | memory a program may execute | optional |
| `openkal.terminal` | an interactive stream's treatment of what is typed | optional |
| `openkal.conn` | a connection to another program -- bytes, messages, handles -- as a pair, at a name in a directory, at an address | optional |
| `openkal.datagram` | a message with a boundary, sent without a connection | optional |
| `openkal.space` | an address space, and a context executing in one | optional |
| `openkal.timeout` | a bound upon operations that would otherwise wait | optional |
| `openkal.map` | a part of a file in the address space | optional |
| `openkal.region` | a range reserved and backed as it is used | optional |
| `openkal.prof` | what a program states about its own work to a measurement | optional |
| `openkal.debug` | the name of an address in a program's own code | optional |
| `openkal.secret` | a secret the environment keeps for the user | optional |
| `openkal.event` | many sources in one wait: reads, writes, accepts, a program's end and a directory's names, completed in one queue (0.27.1) | optional |

An implementation provides an interface in whole or not at all (clause 3); a consumer learns which
from the linker, from `kal_interfaces`, or before building from the package's
`provides-interfaces`. A property that varies within an interface is answered by `kal_props`.

## The shape of the surface

The verbs are general and a resource's kind is a value, not another set of functions
([`model.md`](model.md) has every word and which call answers which need):

- **One handle form, one release.** `struct kal_handle { kind, h }` names a handle of any kind;
  `kal_close` releases any owned handle. Each interface keeps its own handle type in its signatures.
- **One transport.** A connection's shape is chosen when it is opened -- a stream (bytes as written, any
  peer), a stream with handles beside its bytes (a foreign protocol's convention), messages (openkal's
  own, with or without handles) -- and it reaches its peer as a pair, at a name in a
  directory, or at an address. Sending and receiving are the same operations for every shape.
- **One stream view.** `kal_stream_of` gives the stream of a file or a stream-shaped connection.
- **Memory to share is a file with no name** (`KAL_OPEN_ANONYMOUS`), mapped with `openkal.map`.

Only what means the same for every resource is merged (clause 3.4): a file is positioned and a
connection is half-closed, a datagram has no connection, so files, connections and datagrams remain three
interfaces; a pipe (`kal_process_pipe`), a pair of streams made to cross a start, is `openkal.process`'s.

## How an implementation is written

An implementation provides definitions and no modules: the interface belongs to this package.

| | |
| --- | --- |
| [`openkal-linux`](https://github.com/openkal-org/openkal-linux) | on the kernel's own system-call interface |
| [`openkal-macos`](https://github.com/openkal-org/openkal-macos), [`openkal-freebsd`](https://github.com/openkal-org/openkal-freebsd), [`openkal-svr4`](https://github.com/openkal-org/openkal-svr4) | on each kernel's own calls |
| [`openkal-windows`](https://github.com/openkal-org/openkal-windows) | on Win32 and the object manager, using no C runtime symbol |
| [`openkal-uefi`](https://github.com/openkal-org/openkal-uefi), [`openkal-opensbi`](https://github.com/openkal-org/openkal-opensbi), [`openkal-dos`](https://github.com/openkal-org/openkal-dos) | on firmware, and DOS through a DPMI host |
| [`openkal-posix`](https://github.com/openkal-org/openkal-posix), [`openkal-emscripten`](https://github.com/openkal-org/openkal-emscripten) | above a C library |

Above them, [openkal-musl](https://github.com/openkal-org/openkal-musl) is the C library,
[openkal-llvm-runtime](https://github.com/openkal-org/openkal-llvm-runtime) the C++ runtime,
[openkal-image](https://github.com/openkal-org/openkal-image) the image format's loader and tools, and
[openkal-platform](https://github.com/openkal-org/openkal-platform) the version group and the
`<arch>-openkal` targets.

Clause 4 states how the declarations are organised, clause 6 how an interface's absence is expressed,
clause 7 what an implementation must satisfy.
