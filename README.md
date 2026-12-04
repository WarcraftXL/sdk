<div align="center">

<img src="assets/banner.svg" alt="wxl-sdk" width="100%">

[![License](https://img.shields.io/badge/license-GPLv3-d49a45?style=flat-square&labelColor=0a0a0a)](LICENSE)
[![Client](https://img.shields.io/badge/client-3.3.5a%20·%2012340-c9ccd1?style=flat-square&labelColor=0a0a0a)](#build-and-test)
[![SDK](https://img.shields.io/badge/SDK-1.2-d49a45?style=flat-square&labelColor=0a0a0a)](#build-and-test)
[![Platform](https://img.shields.io/badge/platform-Win32-c9ccd1?style=flat-square&labelColor=0a0a0a)](#build-and-test)

</div>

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

## Support

Sponsoring is optional.

<p align="center">
  <a href="https://github.com/sponsors/iThorgrim"><img src="assets/sponsor.svg" alt="Sponsor iThorgrim on GitHub" height="56"></a>
</p>
