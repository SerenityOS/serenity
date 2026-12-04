/*
 * Copyright (c) 2020-2021, the SerenityOS developers.
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <LibTest/TestCase.h>

#include <AK/Array.h>
#include <AK/BitStream.h>
#include <AK/MemoryStream.h>
#include <AK/Random.h>
#include <LibCompress/Deflate.h>
#include <LibCore/File.h>
#include <cstring>

#ifdef AK_OS_SERENITY
#    define TEST_INPUT(x) ("/usr/Tests/LibCompress/deflate-test-files/" x)
#else
#    define TEST_INPUT(x) ("deflate-test-files/" x)
#endif

TEST_CASE(canonical_code_simple)
{
    Array<u8, 32> const code {
        0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05,
        0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05,
        0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05
    };
    Array<u8, 6> const input {
        0x00, 0x42, 0x84, 0xa9, 0xb0, 0x15
    };
    Array<u32, 9> const output {
        0x00, 0x01, 0x01, 0x02, 0x03, 0x05, 0x08, 0x0d, 0x15
    };

    auto const huffman = TRY_OR_FAIL(Compress::CanonicalCode::from_bytes(code));
    auto memory_stream = TRY_OR_FAIL(try_make<FixedMemoryStream>(input));
    LittleEndianInputBitStream bit_stream { move(memory_stream) };

    for (u8 output_byte : output)
        EXPECT_EQ(TRY_OR_FAIL(huffman.read_symbol(bit_stream)), output_byte);
}

TEST_CASE(canonical_code_complex)
{
    Array<u8, 6> const code {
        0x03, 0x02, 0x03, 0x03, 0x02, 0x03
    };
    Array<u8, 4> const input {
        0xa1, 0xf3, 0xa1, 0xf3
    };
    Array<u32, 12> const output {
        0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x00, 0x01, 0x02, 0x03, 0x04, 0x05
    };

    auto const huffman = TRY_OR_FAIL(Compress::CanonicalCode::from_bytes(code));
    auto memory_stream = TRY_OR_FAIL(try_make<FixedMemoryStream>(input));
    LittleEndianInputBitStream bit_stream { move(memory_stream) };

    for (u8 output_byte : output)
        EXPECT_EQ(TRY_OR_FAIL(huffman.read_symbol(bit_stream)), output_byte);
}

TEST_CASE(canonical_code_short_symbols_at_end_of_stream)
{
    Array<u8, 4> const code { 1, 2, 3, 3 };
    Array<u8, 1> const input { 0x07 };
    Array<u32, 6> const output { 3, 0, 0, 0, 0, 0 };

    auto const huffman = TRY_OR_FAIL(Compress::CanonicalCode::from_bytes(code));
    auto memory_stream = TRY_OR_FAIL(try_make<FixedMemoryStream>(input));
    LittleEndianInputBitStream bit_stream { move(memory_stream) };

    for (auto symbol : output)
        EXPECT_EQ(TRY_OR_FAIL(huffman.read_symbol(bit_stream)), symbol);
    EXPECT(huffman.read_symbol(bit_stream).is_error());
}

TEST_CASE(canonical_code_truncated_symbol)
{
    Array<u8, 4> const code { 1, 2, 3, 3 };
    Array<u8, 1> const input { 0x80 };

    auto const huffman = TRY_OR_FAIL(Compress::CanonicalCode::from_bytes(code));
    auto memory_stream = TRY_OR_FAIL(try_make<FixedMemoryStream>(input));
    LittleEndianInputBitStream bit_stream { move(memory_stream) };

    TRY_OR_FAIL(bit_stream.read_bits(7));
    EXPECT(huffman.read_symbol(bit_stream).is_error());
}

TEST_CASE(canonical_code_two_bit_symbol_at_end_of_stream)
{
    Array<u8, 4> const code { 1, 2, 3, 3 };
    Array<u8, 1> const input { 0x40 };

    auto const huffman = TRY_OR_FAIL(Compress::CanonicalCode::from_bytes(code));
    auto memory_stream = TRY_OR_FAIL(try_make<FixedMemoryStream>(input));
    LittleEndianInputBitStream bit_stream { move(memory_stream) };

    TRY_OR_FAIL(bit_stream.read_bits(6));
    EXPECT_EQ(TRY_OR_FAIL(huffman.read_symbol(bit_stream)), 1u);
    EXPECT(huffman.read_symbol(bit_stream).is_error());
}

TEST_CASE(canonical_code_lopsided)
{
    Array<u8, 16> const code { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 15 };
    Array<u8, 17> const input { 0xda, 0xbd, 0xef, 0xf7, 0xf7, 0xef, 0xbf, 0xff, 0xfd, 0xdf, 0xff, 0xfb, 0xff, 0xfe, 0x7f, 0xff, 0x7f };

    auto const huffman = TRY_OR_FAIL(Compress::CanonicalCode::from_bytes(code));
    auto memory_stream = TRY_OR_FAIL(try_make<FixedMemoryStream>(input));
    LittleEndianInputBitStream bit_stream { move(memory_stream) };

    for (size_t symbol = 0; symbol < code.size(); ++symbol)
        EXPECT_EQ(TRY_OR_FAIL(huffman.read_symbol(bit_stream)), symbol);
    EXPECT_EQ(TRY_OR_FAIL(huffman.read_symbol(bit_stream)), 0u);
    EXPECT(huffman.read_symbol(bit_stream).is_error());

    auto truncated_memory_stream = TRY_OR_FAIL(try_make<FixedMemoryStream>(input.span().trim(16)));
    LittleEndianInputBitStream truncated_bit_stream { move(truncated_memory_stream) };
    for (size_t symbol = 0; symbol < code.size() - 1; ++symbol)
        EXPECT_EQ(TRY_OR_FAIL(huffman.read_symbol(truncated_bit_stream)), symbol);
    TRY_OR_FAIL(truncated_bit_stream.read_bit());
    EXPECT(huffman.read_symbol(truncated_bit_stream).is_error());
}

TEST_CASE(canonical_code_stream_error)
{
    class FailingStream final : public FixedMemoryStream {
    public:
        using FixedMemoryStream::FixedMemoryStream;

        virtual bool is_eof() const override { return false; }
        virtual ErrorOr<Bytes> read_some(Bytes bytes) override
        {
            if (FixedMemoryStream::is_eof())
                return Error::from_errno(EIO);
            return FixedMemoryStream::read_some(bytes);
        }
    };

    Array<u8, 4> const code { 1, 2, 3, 3 };
    Array<u8, 1> const input { 0x00 };

    auto const huffman = TRY_OR_FAIL(Compress::CanonicalCode::from_bytes(code));
    auto memory_stream = TRY_OR_FAIL(try_make<FailingStream>(input));
    LittleEndianInputBitStream bit_stream { move(memory_stream) };

    TRY_OR_FAIL(bit_stream.read_bits(7));
    auto result = huffman.read_symbol(bit_stream);
    EXPECT(result.is_error());
    if (result.is_error())
        EXPECT_EQ(result.error().code(), EIO);
}

TEST_CASE(canonical_code_single_symbol_end_of_stream)
{
    Array<u8, 2> const code { 0, 1 };
    Array<u8, 1> const input { 0x00 };

    auto const huffman = TRY_OR_FAIL(Compress::CanonicalCode::from_bytes(code));
    auto memory_stream = TRY_OR_FAIL(try_make<FixedMemoryStream>(input));
    LittleEndianInputBitStream bit_stream { move(memory_stream) };

    for (size_t i = 0; i < 8; ++i)
        EXPECT_EQ(TRY_OR_FAIL(huffman.read_symbol(bit_stream)), 1u);
    EXPECT(huffman.read_symbol(bit_stream).is_error());
}

TEST_CASE(invalid_canonical_code)
{
    Array<u8, 257> code;
    code.fill(0x08);
    EXPECT(Compress::CanonicalCode::from_bytes(code).is_error());
}

TEST_CASE(deflate_decompress_compressed_block)
{
    Array<u8, 28> const compressed {
        0x0B, 0xC9, 0xC8, 0x2C, 0x56, 0x00, 0xA2, 0x44, 0x85, 0xE2, 0xCC, 0xDC,
        0x82, 0x9C, 0x54, 0x85, 0x92, 0xD4, 0x8A, 0x12, 0x85, 0xB4, 0x4C, 0x20,
        0xCB, 0x4A, 0x13, 0x00
    };

    auto const uncompressed = "This is a simple text file :)"sv;

    auto const decompressed = TRY_OR_FAIL(Compress::DeflateDecompressor::decompress_all(compressed));
    EXPECT(decompressed == uncompressed.bytes());
}

TEST_CASE(deflate_decompress_short_end_of_block)
{
    Array<u8, 7> const compressed { 0x4b, 0x4c, 0x4a, 0x4e, 0xc4, 0x86, 0x00 };
    auto const uncompressed = "abcabcabcabcabcabcabcabc"sv;

    auto const decompressed = TRY_OR_FAIL(Compress::DeflateDecompressor::decompress_all(compressed));
    EXPECT(decompressed == uncompressed.bytes());
}

TEST_CASE(deflate_decompress_stream_ending_with_sync_flush)
{
    // This is the output of compressing "This is a simple text file :)" with
    // Z_SYNC_FLUSH instead of Z_FINISH. The stream has bfinal=0 on all blocks
    // and ends with an empty uncompressed block (the sync flush marker).
    // Real-world PNG files can contain such streams. This shows that zlib is fine decompressing such streams:
    //     python3 -c "import sys, zlib
    //         c = zlib.compressobj(zlib.Z_DEFAULT_COMPRESSION, zlib.DEFLATED, -15)
    //         sys.stdout.buffer.write(c.compress(b'This is a simple text file :)') + c.flush(zlib.Z_SYNC_FLUSH))" |
    //     python3 -c "import sys, zlib; print(zlib.decompressobj(-15).decompress(sys.stdin.buffer.read()))"
    // To get the contents of `compressed`, pipe the first command into `xxd -i` instead.
    Array<u8, 32> const compressed {
        0x0A, 0xC9, 0xC8, 0x2C, 0x56, 0x00, 0xA2, 0x44, 0x85, 0xE2, 0xCC, 0xDC,
        0x82, 0x9C, 0x54, 0x85, 0x92, 0xD4, 0x8A, 0x12, 0x85, 0xB4, 0x4C, 0x20,
        0xCB, 0x4A, 0x13, 0x00, 0x00, 0x00, 0xFF, 0xFF
    };

    auto const uncompressed = "This is a simple text file :)"sv;

    auto const decompressed = TRY_OR_FAIL(Compress::DeflateDecompressor::decompress_all(compressed));
    EXPECT(decompressed == uncompressed.bytes());
}

TEST_CASE(deflate_decompress_uncompressed_block)
{
    Array<u8, 18> const compressed {
        0x01, 0x0d, 0x00, 0xf2, 0xff, 0x48, 0x65, 0x6c, 0x6c, 0x6f, 0x2c, 0x20,
        0x57, 0x6f, 0x72, 0x6c, 0x64, 0x21
    };

    auto const uncompressed = "Hello, World!"sv;

    auto const decompressed = TRY_OR_FAIL(Compress::DeflateDecompressor::decompress_all(compressed));
    EXPECT(decompressed == uncompressed.bytes());
}

TEST_CASE(deflate_decompress_multiple_blocks)
{
    Array<u8, 84> const compressed {
        0x00, 0x1f, 0x00, 0xe0, 0xff, 0x54, 0x68, 0x65, 0x20, 0x66, 0x69, 0x72,
        0x73, 0x74, 0x20, 0x62, 0x6c, 0x6f, 0x63, 0x6b, 0x20, 0x69, 0x73, 0x20,
        0x75, 0x6e, 0x63, 0x6f, 0x6d, 0x70, 0x72, 0x65, 0x73, 0x73, 0x65, 0x64,
        0x53, 0x48, 0xcc, 0x4b, 0x51, 0x28, 0xc9, 0x48, 0x55, 0x28, 0x4e, 0x4d,
        0xce, 0x07, 0x32, 0x93, 0x72, 0xf2, 0x93, 0xb3, 0x15, 0x32, 0x8b, 0x15,
        0x92, 0xf3, 0x73, 0x0b, 0x8a, 0x52, 0x8b, 0x8b, 0x53, 0x53, 0xf4, 0x00
    };

    auto const uncompressed = "The first block is uncompressed and the second block is compressed."sv;

    auto const decompressed = TRY_OR_FAIL(Compress::DeflateDecompressor::decompress_all(compressed));
    EXPECT(decompressed == uncompressed.bytes());
}

TEST_CASE(deflate_decompress_zeroes)
{
    Array<u8, 20> const compressed {
        0xed, 0xc1, 0x01, 0x0d, 0x00, 0x00, 0x00, 0xc2, 0xa0, 0xf7, 0x4f, 0x6d,
        0x0f, 0x07, 0x14, 0x00, 0x00, 0x00, 0xf0, 0x6e
    };

    Array<u8, 4096> const uncompressed { 0 };

    auto const decompressed = TRY_OR_FAIL(Compress::DeflateDecompressor::decompress_all(compressed));
    EXPECT(uncompressed == decompressed.bytes());
}

TEST_CASE(deflate_round_trip_store)
{
    auto original = ByteBuffer::create_uninitialized(1024).release_value();
    fill_with_random(original);
    auto compressed = TRY_OR_FAIL(Compress::DeflateCompressor::compress_all(original, Compress::DeflateCompressor::CompressionLevel::STORE));
    auto uncompressed = TRY_OR_FAIL(Compress::DeflateDecompressor::decompress_all(compressed));
    EXPECT(uncompressed == original);
}

TEST_CASE(deflate_round_trip_compress)
{
    auto original = ByteBuffer::create_zeroed(2048).release_value();
    fill_with_random(original.bytes().trim(1024)); // we pre-filled the second half with 0s to make sure we test back references as well
    // Since the different levels just change how much time is spent looking for better matches, just use fast here to reduce test time
    auto compressed = TRY_OR_FAIL(Compress::DeflateCompressor::compress_all(original, Compress::DeflateCompressor::CompressionLevel::FAST));
    auto uncompressed = TRY_OR_FAIL(Compress::DeflateDecompressor::decompress_all(compressed));
    EXPECT(uncompressed == original);
}

TEST_CASE(deflate_round_trip_compress_large)
{
    auto size = Compress::DeflateCompressor::block_size * 2;
    auto original = ByteBuffer::create_uninitialized(size).release_value(); // Compress a buffer larger than the maximum block size to test the sliding window mechanism
    fill_with_random(original);
    // Since the different levels just change how much time is spent looking for better matches, just use fast here to reduce test time
    auto compressed = TRY_OR_FAIL(Compress::DeflateCompressor::compress_all(original, Compress::DeflateCompressor::CompressionLevel::FAST));
    auto uncompressed = TRY_OR_FAIL(Compress::DeflateDecompressor::decompress_all(compressed));
    EXPECT(uncompressed == original);
}

TEST_CASE(deflate_compress_literals)
{
    // This byte array is known to not produce any back references with our lz77 implementation even at the highest compression settings
    Array<u8, 0x13> test { 0, 0, 0, 0, 0x72, 0, 0, 0xee, 0, 0, 0, 0x26, 0, 0, 0, 0x28, 0, 0, 0x72 };
    [[maybe_unused]] auto compressed = TRY_OR_FAIL(Compress::DeflateCompressor::compress_all(test, Compress::DeflateCompressor::CompressionLevel::GOOD));
}

TEST_CASE(ossfuzz_63183)
{
    auto path = TEST_INPUT("clusterfuzz-testcase-minimized-FuzzDeflateCompression-6163230961303552.fuzz"sv);
    auto test_file = TRY_OR_FAIL(Core::File::open(path, Core::File::OpenMode::Read));
    auto test_data = TRY_OR_FAIL(test_file->read_until_eof());
    auto compressed = TRY_OR_FAIL(Compress::DeflateCompressor::compress_all(test_data, Compress::DeflateCompressor::CompressionLevel::GOOD));
    auto decompressed = TRY_OR_FAIL(Compress::DeflateDecompressor::decompress_all(compressed));
    EXPECT(test_data == decompressed);
}

TEST_CASE(ossfuzz_58046)
{
    auto path = TEST_INPUT("clusterfuzz-testcase-minimized-FuzzDeflateDecompression-5523852259360768.fuzz"sv);
    auto test_file = TRY_OR_FAIL(Core::File::open(path, Core::File::OpenMode::Read));
    auto test_data = TRY_OR_FAIL(test_file->read_until_eof());
    EXPECT(Compress::DeflateDecompressor::decompress_all(test_data).is_error());
}
