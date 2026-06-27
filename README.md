# Fenir Protocol Library

A C/C++ library implementing the Fenir Protocol (FP) for structured binary communication.

## Build

```bash
mkdir build && cd build
cmake .. && make
```

Or for fuzzing:

```bash
CXX=clang++ CXXFLAGS="-fsanitize=fuzzer-no-link,address" LIB_FUZZING_ENGINE="-fsanitize=fuzzer,address" .clusterfuzzlite/build.sh
```

## Structure

- `src/` - Library source code
- `fuzz/` - Fuzzing harnesses and corpus
- `.clusterfuzzlite/` - ClusterFuzzLite integration

## Fuzz Targets

- `parser_fuzzer` - Frame parsing and session management
- `decoder_fuzzer` - Decoder, compression, and security operations
