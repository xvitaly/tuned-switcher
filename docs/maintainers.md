# Notes for package maintainers

## Build recommendations

If your distribution has standard build flags, the project should use them. Otherwise, we recommend the following:

```sh
export CXXFLAGS="-O2 -fexceptions -fPIC -pipe -Wall -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=2 -D_GLIBCXX_ASSERTIONS -fasynchronous-unwind-tables -fstack-protector-strong -fcf-protection"
export LDFLAGS="-Wl,-z,relro -Wl,--as-needed -Wl,-z,now"
```

We also recommend using the `RelWithDebInfo` build configuration to include debug information, which is very useful for obtaining high-quality stack traces when reporting bugs.

## Packaging recommendations

Please do not disable core features without a compelling reason, as this will degrade the user experience.

## Link-time optimizations

This project supports link-time optimizations, which can be enabled by setting the `-DLINK_ENABLE_OPTIMIZATIONS:BOOL=ON` configuration option.

Please note that Qt has known issues when using certain C++ compilers with link-time optimizations (LTO) enabled. If the program crashes upon startup within the `main()` function, try using a different compiler or disable LTO entirely.
