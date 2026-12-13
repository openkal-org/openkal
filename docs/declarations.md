# openkal: the declarations

How the contract is distributed and what a build knows about it; the README points here.

## Two forms, one statement

The contract is a C ABI; its canonical consumer, a C library ported onto openkal, is a C translation
unit. The header is the statement and includes nothing, so that a freestanding target can use it. Each
module includes its header in the global module fragment and exports the names, adding what C++ can
check: frozen layouts asserted, capability words as types that do not mix. `SURFACE.txt` is compared
against both (`tools/check-declarations.sh`, and `tests/cts/src/declarations.c`).

## What a program was built against

`openkal.buildinfo` (clause 6.8) is generated for each build by this package's `build.mcpp`: the
specification's version, the implementation the build resolved (`kal::buildinfo::implementation`,
`openkal-linux@0.28.0`), the interfaces it states and the target, as constants. It is not an
interface and has no C form. A program selects code with `if constexpr
(kal::buildinfo::provides(kal::iface::conn))` where the build states the interfaces, and asks
`kal_interfaces()` where it does not (a library built alone, an ok image). The build program reads the
layer through the engine's interface (`import mcpp;`, `observes`), so this package needs mcpp
2026.12.13.1 or later.

## What is built, and by what

| | Linux | macOS | Windows |
| --- | --- | --- | --- |
| gcc | ✓ | -- | ✓ (PE, GNU CRT) |
| llvm | ✓ | ✓ | ✓ (MSVC ABI) |
| msvc | -- | -- | ✓ |
