# openkal

openkal is a portable kernel application binary interface: what a program receives from a kernel ---
streams, files, memory, processes, time, connections to other programs --- stated once and implemented
on each system. This repository holds the specification, its declarations, and the suite an
implementation runs against itself.

```cpp
import openkal.stream;

int main() {
    const char greeting[] = "hello\n";
    kal::write(kal::out(), greeting, sizeof(greeting) - 1);
}
```

The source names no system. The manifest names the contract and one implementation per target:

```toml
[dependencies]
openkal = "^0.27.6"

[target.'cfg(os = "linux")'.dependencies]
openkal-linux = "^0.28.11"
```

| | |
| --- | --- |
| [`SPEC.md`](SPEC.md) | the specification (normative) |
| [`SURFACE.txt`](SURFACE.txt), [`IMAGE-SURFACE.txt`](IMAGE-SURFACE.txt) | every name an implementation exports, and every name a built image may import (normative) |
| [`include/`](include/), [`src/`](src/) | the declarations: C headers, and C++ modules over them |
| [`tests/cts/`](tests/cts/) | the conformance suite: `bash tools/run-conformance.sh openkal-linux . full` |
| [`kit/`](docs/kit.md) | facilities composed of these interfaces, which are not part of the specification |

- [The model](docs/model.md) in one page: resources, handles, which call answers which need.
- [The interfaces](docs/interfaces.md), and the implementations for Linux, macOS, Windows, the BSDs, firmware
  and others.
- [What a consumer may assume](docs/consumers.md), and the layers above: a C library, a C++ runtime, images.
- [The declarations](docs/declarations.md) and [conformance](docs/conformance.md).
- [Changes](docs/CHANGES.md): an interface only grows; a version that breaks consumers has a
  [migration note](docs/migration/).

## License

Apache-2.0.
