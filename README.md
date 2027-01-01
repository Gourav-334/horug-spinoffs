# HORUG spin-offs

Sample applications built with EFLAM's HORUG runtime.

## Get the source

Clone with the pinned EFLAM dependency:

```sh
git clone --recurse-submodules https://github.com/Gourav-334/horug-spinoffs.git
```

If you already cloned this repository, initialize the dependency with:

```sh
git submodule update --init --recursive
```

EFLAM is pinned under `third_party/eflam` at `horug-v1.0.3`. The submodule
provides the HORUG C headers, sources, and a bundled static archive. Rebuild
from source to use the latest loader changes. The root CMake build compiles
the pinned source and shared adapter; see
[`docs/architecture.md`](docs/architecture.md) for the audited API and current
limitations.

## Build and run

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
./build/horug_foundation examples/foundation/controller.eflam GO
```

The foundation example prints a structured result and a HORUG execution trace.
