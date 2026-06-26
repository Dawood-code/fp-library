#!/usr/bin/env python3
"""Generate seed corpus files for the cork library fuzzers."""

import struct
import os
import zlib

CORPUS_DIRS = [
    "fuzz/corpus/parser_fuzzer",
    "fuzz/corpus/decoder_fuzzer",
]

CORK_MAGIC = 0x4B524F43
CORK_VERSION = 0x01

def crc32(data):
    return zlib.crc32(data) & 0xFFFFFFFF

def write_frame(payload_type, payload):
    header = struct.pack("<IBB", CORK_MAGIC, CORK_VERSION, 0)  # magic, version, flags
    header += struct.pack("<I", len(payload))  # payload_len
    header += struct.pack("B", payload_type)  # payload_type
    checksum = crc32(payload)
    footer = struct.pack("<I", checksum)
    return header + payload + footer

def make_varint(value):
    result = bytearray()
    while True:
        byte = value & 0x7F
        value >>= 7
        if value:
            byte |= 0x80
        result.append(byte)
        if not value:
            break
    return bytes(result)

def make_tag(field_number, wire_type):
    return make_varint((field_number << 3) | wire_type)

def make_field_varint(field_number, value):
    return make_tag(field_number, 0) + make_varint(value)

def make_field_fixed32(field_number, value):
    return make_tag(field_number, 5) + struct.pack("<I", value)

def make_field_length(field_number, data):
    return make_tag(field_number, 2) + make_varint(len(data)) + data

def make_message_field(field_number, fields_bytes):
    return make_field_length(field_number, fields_bytes)

# === PARSER FUZZER SEEDS ===

# Seed 1: Simple session create + message
def seed_parser_1():
    frames = bytearray()
    # Session create (session_id = 1)
    session_payload = struct.pack("B", 1) + struct.pack("<I", 1)  # CORK_SESSION_CREATE, id=1
    frames.extend(write_frame(2, bytes(session_payload)))

    # Simple message: field 3 = int32(42)
    msg_payload = make_field_varint(3, 42)
    frames.extend(write_frame(1, msg_payload))

    return bytes(frames)

# Seed 2: Session + transaction + message + commit
def seed_parser_2():
    frames = bytearray()

    # Session create (id=1)
    frames.extend(write_frame(2, struct.pack("B", 1) + struct.pack("<I", 1)))

    # Begin transaction (id=100)
    trans_payload = struct.pack("B", 1) + struct.pack("<I", 1) + struct.pack("<I", 100)
    frames.extend(write_frame(3, bytes(trans_payload)))

    # Message: field 1 = string("hello"), field 3 = int32(100)
    msg_payload = make_field_length(1, b"hello") + make_field_varint(3, 100)
    frames.extend(write_frame(1, msg_payload))

    # Commit
    frames.extend(write_frame(3, struct.pack("B", 2) + struct.pack("<I", 1)))

    return bytes(frames)

# Seed 3: Session with resource and message referencing it
def seed_parser_3():
    frames = bytearray()

    # Session create (id=1)
    frames.extend(write_frame(2, struct.pack("B", 1) + struct.pack("<I", 1)))

    # Begin transaction (id=200)
    frames.extend(write_frame(3, struct.pack("B", 1) + struct.pack("<I", 1) + struct.pack("<I", 200)))

    # Create resource type=BUFFER(1), id=50, data="resource_data"
    res_data = b"resource_data"
    res_payload = struct.pack("B", 5) + struct.pack("<I", 1) + struct.pack("<I", 50) + struct.pack("<I", 1) + res_data
    frames.extend(write_frame(2, bytes(res_payload)))

    # Message with resource reference (field 6 = resource ref via varint=50)
    msg_payload = make_field_varint(6, 50) + make_field_length(1, b"status_ok")
    frames.extend(write_frame(1, msg_payload))

    # Commit transaction
    frames.extend(write_frame(3, struct.pack("B", 2) + struct.pack("<I", 1)))

    return bytes(frames)

# Seed 4: Nested messages
def seed_parser_4():
    frames = bytearray()
    frames.extend(write_frame(2, struct.pack("B", 1) + struct.pack("<I", 42)))

    inner = make_field_varint(3, 7) + make_field_length(1, b"inner")
    outer = make_message_field(10, inner) + make_field_varint(3, 99)
    frames.extend(write_frame(1, outer))

    return bytes(frames)

# Seed 5: Group frame containing sub-frames
def seed_parser_5():
    frames = bytearray()

    session_frame = write_frame(2, struct.pack("B", 1) + struct.pack("<I", 77))
    msg_frame = write_frame(1, make_field_varint(3, 255) + make_field_length(1, b"group_test"))

    group_payload = session_frame + msg_frame
    frames.extend(write_frame(5, group_payload))

    return bytes(frames)

# === DECODER FUZZER SEEDS ===

# Seed 1: Simple message with a few fields
def seed_decoder_1():
    return make_field_varint(3, 100) + make_field_length(1, b"hello world") + make_field_fixed32(9, 0x3F800000)

# Seed 2: Nested message
def seed_decoder_2():
    inner = make_field_varint(3, 42) + make_field_length(1, b"nested")
    return make_message_field(2, inner) + make_field_varint(3, 1)

# Seed 3: Deeply nested messages (3 levels)
def seed_decoder_3():
    level3 = make_field_varint(3, 999) + make_field_length(1, b"deep_3")
    level2 = make_message_field(5, level3) + make_field_varint(3, 888)
    level1 = make_message_field(2, level2) + make_field_varint(3, 777)
    return level1

# Seed 4: Message with various field types
def seed_decoder_4():
    payload = bytearray()
    payload.extend(make_field_varint(3, -42))
    payload.extend(make_field_length(1, b"test_string_value"))
    payload.extend(make_field_fixed32(9, 0x40400000))
    payload.extend(make_field_varint(7, 0xDEADBEEF))
    payload.extend(make_field_varint(8, 1))
    return bytes(payload)

# Seed 5: Message with bytes field
def seed_decoder_5():
    binary_data = bytes(range(32))
    payload = make_field_length(4, binary_data) + make_field_varint(3, 0x100)
    return payload


def main():
    for d in CORPUS_DIRS:
        os.makedirs(d, exist_ok=True)

    # Write parser_fuzzer seeds
    seeds_parser = [
        ("simple_session", seed_parser_1()),
        ("transact_flow", seed_parser_2()),
        ("resource_msg", seed_parser_3()),
        ("nested_messages", seed_parser_4()),
        ("group_frame", seed_parser_5()),
    ]
    for name, data in seeds_parser:
        fname = f"fuzz/corpus/parser_fuzzer/{name}.bin"
        with open(fname, "wb") as f:
            f.write(data)
        print(f"Parser seed: {fname} ({len(data)} bytes)")

    # Write decoder_fuzzer seeds
    seeds_decoder = [
        ("simple_fields", seed_decoder_1()),
        ("nested_msg", seed_decoder_2()),
        ("deeply_nested", seed_decoder_3()),
        ("mixed_types", seed_decoder_4()),
        ("bytes_field", seed_decoder_5()),
    ]
    for name, data in seeds_decoder:
        fname = f"fuzz/corpus/decoder_fuzzer/{name}.bin"
        with open(fname, "wb") as f:
            f.write(data)
        print(f"Decoder seed: {fname} ({len(data)} bytes)")

    print("\nSeed generation complete!")


if __name__ == "__main__":
    main()
