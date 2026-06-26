#!/bin/bash -euo pipefail

SRC_DIR="${SRC:-.}"

CXX="${CXX:-clang++}"
CXXFLAGS="${CXXFLAGS:--fsanitize=fuzzer-no-link -g -O1 -fno-omit-frame-pointer}"
LIB_FUZZING_ENGINE="${LIB_FUZZING_ENGINE:--fsanitize=fuzzer}"
OUT="${OUT:-$SRC_DIR/build}"

INCLUDE_DIR="$SRC_DIR/src/include"

mkdir -p "$OUT"

SOURCE_FILES=(
    "$SRC_DIR/src/buffer.c"
    "$SRC_DIR/src/reader.c"
    "$SRC_DIR/src/writer.c"
    "$SRC_DIR/src/resource.c"
    "$SRC_DIR/src/schema.c"
    "$SRC_DIR/src/message.c"
    "$SRC_DIR/src/session.c"
    "$SRC_DIR/src/decoder.c"
    "$SRC_DIR/src/encoder.c"
    "$SRC_DIR/src/parser.c"
    "$SRC_DIR/src/stream.c"
    "$SRC_DIR/src/context.c"
    "$SRC_DIR/src/pool.c"
    "$SRC_DIR/src/string_table.c"
    "$SRC_DIR/src/ast.c"
    "$SRC_DIR/src/query.c"
    "$SRC_DIR/src/path.c"
    "$SRC_DIR/src/validator.c"
    "$SRC_DIR/src/serializer.c"
    "$SRC_DIR/src/iterator.c"
    "$SRC_DIR/src/config.c"
    "$SRC_DIR/src/registry.c"
    "$SRC_DIR/src/debug.c"
    "$SRC_DIR/src/compat.c"
)

echo "Building parser_fuzzer..."
$CXX $CXXFLAGS \
    -I"$INCLUDE_DIR" \
    "${SOURCE_FILES[@]}" \
    "$SRC_DIR/fuzz/parser_fuzzer.cc" \
    $LIB_FUZZING_ENGINE \
    -o "$OUT/parser_fuzzer"

echo "Building decoder_fuzzer..."
$CXX $CXXFLAGS \
    -I"$INCLUDE_DIR" \
    "${SOURCE_FILES[@]}" \
    "$SRC_DIR/fuzz/decoder_fuzzer.cc" \
    $LIB_FUZZING_ENGINE \
    -o "$OUT/decoder_fuzzer"

echo "Done. Binaries in $OUT"
ls -la "$OUT/"
