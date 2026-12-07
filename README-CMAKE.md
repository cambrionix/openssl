# Static CMake build

This branch adds a native CMake build that produces static `libcrypto` and
`libssl` without Perl, NASM or `make`, so the libraries can be built as part of
a parent CMake project on Windows, macOS and Linux.

```cmake
add_subdirectory(openssl)
target_link_libraries(app PRIVATE OpenSSL::SSL OpenSSL::Crypto)
```

## Configuration

The libraries are built with the equivalent of:

    no-asm no-shared no-module no-dso no-engine no-tests no-docs
    no-autoload-config no-winstore

The default, base and legacy providers are linked into `libcrypto`.

| Cache variable       | Default                                                                 |
|----------------------|-------------------------------------------------------------------------|
| `OPENSSL_OPENSSLDIR` | `C:/Program Files/Cambrionix/OpenSSL`, `/private/etc/ssl` or `/etc/ssl` |
| `OPENSSL_MODULESDIR` | `${OPENSSL_OPENSSLDIR}/ossl-modules`                                    |
| `OPENSSL_BUILD_TESTS`| `ON` when this is the top level project                                 |

`OPENSSL_OPENSSLDIR` is where libcrypto looks for `openssl.cnf`, `certs` and
`cert.pem`. On Windows it defaults to a directory that only administrators can
write to.

The MSVC runtime library, macOS deployment target and macOS architectures are
taken from the parent project. When built on its own, the static MSVC runtime
(`/MT` or `/MTd`) is used.

## Updating OpenSSL

After merging a new upstream release, regenerate the source lists and the
generated files on a Unix host with Perl and `make`:

    perl cmake/update-generated.pl

This writes `cmake/OpenSSLSources.cmake`, `cmake/configuration.h.cmake` and the
platform independent generated headers and sources, which are committed. The
platform dependent headers are written to the build directory from the
templates in `cmake/`.
