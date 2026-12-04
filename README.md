# wxl-sdk

The WarcraftXL SDK is what an extension builds against: the headers, the game bindings, the client's offsets and a CMake package.

## Build and test

Windows:

```sh
cmake -S wxl-sdk -B build -A Win32
cmake --build build --config Release
ctest --test-dir build -C Release
```

Linux:

```sh
./build.sh --test
```

Documentation: wxl_docs/sdk
