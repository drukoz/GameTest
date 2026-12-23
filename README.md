# DDR

Engine-agnostic C++20 core library (`ddr_core`) for a Dance Dance Revolution style game, later wrapped by an Unreal Engine 5 plugin.

## Build

```sh
cmake -S core -B build -DCMAKE_BUILD_TYPE=Debug && cmake --build build -j 8
```

## Test

```sh
ctest --test-dir build --output-on-failure
```

Run a single test, for example:

```sh
ctest --test-dir build -R '^test_judge$' --output-on-failure
```
