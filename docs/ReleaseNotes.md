# cppjit 0.1.0b1 Release Notes

This document contains the release notes for cppjit 0.1.0b1, an
automatic Python-C++ interoperability layer and bindings generator
built on CppInterOp and the LLVM compiler infrastructure. If you are
reading this file from a git checkout, it describes the *next* release,
not the current one. The notes of previously released versions are
archived on the
[releases page](https://github.com/compiler-research/cppjit/releases).

This release supports Python 3.12-3.15 and LLVM 21-22.

## Highlights

- ...

## New features

- For Python 3.15 and later, cppjit builds against the free-threading
  stable ABI (abi3t, PEP 803): a single wheel, tagged
  `cp315-abi3.abi3t`, installs on every Python from 3.15 on, with or
  without the GIL. The CMake option `CPPJIT_STABLE_ABI` (on by default
  for Python 3.15+) controls this. On free-threaded Python, importing
  cppjit still enables the GIL.

## Deprecated features

- ...

## Backwards incompatible changes

- ...

## Other changes

- The cpyrt extension types (`CPPScope`, `CPPInstance`, `CPPOverload`,
  ...) are now heap types, and the extension module uses multi-phase
  initialization; it can be loaded only once per process and is not
  supported in subinterpreters.
- The internal `cppjit._backend.InstanceMethod` type is gone; methods
  that cppjit adds to classes in C++ are now plain method descriptors.

- `import cppjit` raises a `RuntimeError` when the C++ standard headers do
  not parse, for example on a host without a C++ toolchain.

## Contributors

Special thanks to everyone who contributed to this release:

- ...

<!-- Contributors since the previous release, with commit counts, in
alphabetical order:
 git log --pretty='%an' v0.1.0a1..HEAD | sort | uniq -c
-->
