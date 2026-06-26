# libcork — A Compact Binary Serialization Library

libcork is a C library for binary serialization of structured messages using a compact, schema-driven wire format. It provides a complete stack for encoding, decoding, parsing, validating, and manipulating hierarchically structured data, similar in spirit to Protocol Buffers but with a focus on minimal overhead and deterministic framing.

## Purpose

libcork was designed for embedded and high-performance systems where wire size and parsing speed matter. It uses a TLV (type–length–value) encoding scheme with varint compression for small integers, supporting nested messages, resource references, and user-defined types. The library also includes a transaction-aware session layer, an expression-based query system, and an AST representation for in-memory message manipulation.

## Wire Format

Each message is a sequence of tagged fields. Every field begins with a varint-encoded tag that packs both a field number and a wire type:

```
tag    = (field_number << 3) | wire_type
value  = varint | fixed32 | fixed64 | length-delimited
```

| Wire Type | Encoding               |
|-----------|------------------------|
| 0         | Varint                 |
| 1         | Fixed 64-bit           |
| 2         | Length-delimited       |
| 5         | Fixed 32-bit           |

Messages can be grouped into frames with a 12-byte header (magic bytes, version, flags, payload length) and an optional CRC32 checksum.

## Code Organization

### Core Modules (`src/`)

| File                | Responsibility                                      |
|---------------------|-----------------------------------------------------|
| `buffer.c`          | Dynamic byte buffer with varint/fixed read/write    |
| `reader.c` / `writer.c` | Typed field-level reading and writing           |
| `encoder.c` / `decoder.c` | Message serialization and deserialization     |
| `message.c`         | Message and field value management                  |
| `session.c`         | Session lifecycle, transactions, resource tracking  |
| `parser.c`          | Frame-level parser that demuxes into sessions       |
| `stream.c`          | Bytestream abstraction over raw memory buffers      |
| `context.c`         | Top-level context that ties parser, sessions, schema together |
| `schema.c`          | Schema definitions, field lookup, merge/compatibility checks |
| `resource.c`        | Binary blob resources with reference counting       |
| `pool.c`            | Arena allocator for bulk temporary allocations      |
| `string_table.c`    | String interning table for memory deduplication     |
| `ast.c`             | Abstract syntax tree for in-memory message views    |
| `query.c`           | Expression-based query parser and evaluator         |
| `path.c`            | Field path resolution (e.g., `/1/3/2`)              |
| `validator.c`       | Schema-driven message validation with constraints   |
| `serializer.c`      | Multi-format output (debug, JSON, XML, proto-like)  |
| `iterator.c`        | Preorder/postorder tree and message field iterators |
| `config.c`          | Typed configuration registry (int/bool/string/float)|
| `registry.c`        | Type handler registry for custom decoder/encoder    |
| `debug.c`           | Diagnostic logging, tracing, hex dump utilities     |
| `compat.c`          | Portability helpers (UTF-8, base64, hex, URL, etc.) |

### Headers (`src/include/cork/`)

Each module has a corresponding header under `src/include/cork/`. The main entry point header is `types.h` which defines all core types, enums, and constants.

### Fuzzing Harnesses (`fuzz/`)

| Harness             | Target                                  |
|---------------------|-----------------------------------------|
| `parser_fuzzer.cc`  | Frame-level parser (feeds frames, exercises session + resolver) |
| `decoder_fuzzer.cc` | Message decoder (feeds raw field data to `cork_decoder_decode_message`) |

### Seed Corpora (`fuzz/corpus/`)

- `parser_fuzzer/` — 5 seed files (36–124 bytes each) containing valid Cork frames with nested messages and resource references.
- `decoder_fuzzer/` — 5 seed files (12–37 bytes each) containing raw encoded messages.

### Build & Fuzz

```bash
# Standalone compile (all modules)
cd .clusterfuzzlite && bash build.sh

# Or use the environment-based build:
export CXX=clang++
export CXXFLAGS="-fsanitize=fuzzer-no-link -g -O1"
export LIB_FUZZING_ENGINE="-fsanitize=fuzzer"
export OUT=./build
bash .clusterfuzzlite/build.sh
```

## License

MIT — Copyright (c) 2026 Eman Fatima. See [LICENSE](LICENSE).
