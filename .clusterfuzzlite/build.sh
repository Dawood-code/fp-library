#!/bin/bash -eu

# Build script for ClusterFuzzLite
# Uses $CXX, $CXXFLAGS, $LIB_FUZZING_ENGINE
# Writes fuzz targets to $OUT

SRC_DIR="${SRCDIR:-src}"
FUZZ_DIR="${SRCDIR:-fuzz}"
OUT_DIR="${OUT:-.}"

# Build the static library
LIB_FILE="${OUT_DIR}/libfp.a"
SRCS=$(find "${SRC_DIR}" -name 'fp_*.cpp' | sort)

# Build all object files
OBJS=""
for src in $SRCS; do
    obj="${OUT_DIR}/$(basename ${src%.cpp}).o"
    $CXX $CXXFLAGS -I"${SRC_DIR}" -c "$src" -o "$obj"
    OBJS="$OBJS $obj"
done

# Archive into static library
ar rcs "$LIB_FILE" $OBJS

# Build parser_fuzzer
$CXX $CXXFLAGS -I"${SRC_DIR}" \
    "${FUZZ_DIR}/parser_fuzzer.cc" \
    "$LIB_FILE" \
    $LIB_FUZZING_ENGINE \
    -o "${OUT_DIR}/parser_fuzzer"

# Build decoder_fuzzer
$CXX $CXXFLAGS -I"${SRC_DIR}" \
    "${FUZZ_DIR}/decoder_fuzzer.cc" \
    "$LIB_FILE" \
    $LIB_FUZZING_ENGINE \
    -o "${OUT_DIR}/decoder_fuzzer"

# Copy corpus directories
if [ -d "${FUZZ_DIR}/corpus/parser_fuzzer" ]; then
    cp -r "${FUZZ_DIR}/corpus/parser_fuzzer" "${OUT_DIR}/parser_fuzzer_seed_corpus"
fi

if [ -d "${FUZZ_DIR}/corpus/decoder_fuzzer" ]; then
    cp -r "${FUZZ_DIR}/corpus/decoder_fuzzer" "${OUT_DIR}/decoder_fuzzer_seed_corpus"
fi

# Copy dictionary
if [ -f "${FUZZ_DIR}/dictionary.txt" ]; then
    cp "${FUZZ_DIR}/dictionary.txt" "${OUT_DIR}/"
fi

echo "Build completed successfully"
echo "  Targets: parser_fuzzer, decoder_fuzzer"
echo "  Output dir: ${OUT_DIR}"
