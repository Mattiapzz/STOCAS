# out_of_tree_consumer (M10-T3)

A genuinely separate CMake project that only ever builds against an
**installed** copy of stocas, found via `find_package(stocas)`. This is the
real test that `install()`/export targets actually work for a downstream
project (CLAUDE.md §6) - not just that the in-tree build works.

It is deliberately **not** `add_subdirectory()`'d from the main build (see
`examples/CMakeLists.txt`'s comment) - `stocas` isn't installed yet while
building itself.

## Running it

From the repository root, install stocas somewhere (static, the project
default):

```sh
cmake -S . -B build/install-static -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX=/tmp/stocas-install-static \
  -DSTOCAS_BUILD_TESTS=OFF -DSTOCAS_BUILD_EXAMPLES=OFF
cmake --build build/install-static -j
cmake --install build/install-static
```

Then configure and build this project against that install:

```sh
cmake -S examples/out_of_tree_consumer -B build/consumer \
  -DCMAKE_PREFIX_PATH=/tmp/stocas-install-static -DCMAKE_BUILD_TYPE=Release
cmake --build build/consumer -j
./build/consumer/out_of_tree_consumer
```

It should print `out_of_tree_consumer: all checks passed` and exit `0`.

Repeat with `-DBUILD_SHARED_LIBS=ON` added to the first `cmake -S .` command
(and a different `CMAKE_INSTALL_PREFIX`) to validate the shared-library
install path too - `.github/workflows/ci.yml`'s `out-of-tree-consumer` job
does exactly this, both ways, on every push/PR.
