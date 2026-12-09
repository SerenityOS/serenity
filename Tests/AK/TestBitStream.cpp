/*
 * Copyright (c) 2023, Tim Schumacher <timschumi@gmx.de>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <AK/BitStream.h>
#include <AK/MemoryStream.h>
#include <LibTest/TestCase.h>

using namespace Test::Randomized;

TEST_CASE(little_endian_peek_past_end)
{
    Array<u8, 1> const input { 0xf0 };
    auto memory_stream = TRY_OR_FAIL(try_make<FixedMemoryStream>(input));
    LittleEndianInputBitStream stream { move(memory_stream) };

    EXPECT_EQ(TRY_OR_FAIL(stream.read_bits(5)), 0x10u);
    EXPECT_EQ(TRY_OR_FAIL(stream.peek_bits_possibly_past_end(8)), 0x07u);
    EXPECT(stream.peek_bits(8).is_error());
    EXPECT(stream.read_bits(8).is_error());
    EXPECT_EQ(TRY_OR_FAIL(stream.read_bits(3)), 0x07u);
    EXPECT_EQ(TRY_OR_FAIL(stream.peek_bits_possibly_past_end(8)), 0u);
    EXPECT(stream.read_bit().is_error());
}

TEST_CASE(little_endian_peek_past_end_fill_with_zero)
{
    Array<u8, 1> const input { 0xf0 };
    auto memory_stream = TRY_OR_FAIL(try_make<FixedMemoryStream>(input));
    LittleEndianInputBitStream stream { move(memory_stream), LittleEndianInputBitStream::FillWithZero };

    EXPECT_EQ(TRY_OR_FAIL(stream.read_bits(5)), 0x10u);
    EXPECT_EQ(TRY_OR_FAIL(stream.peek_bits_possibly_past_end(8)), 0x07u);
    EXPECT_EQ(TRY_OR_FAIL(stream.read_bits(8)), 0x07u);
    EXPECT_EQ(TRY_OR_FAIL(stream.read_bits(8)), 0u);
}

// Note: This does not do any checks on the internal representation, it just ensures that the behavior of the input and output streams match.
TEST_CASE(little_endian_bit_stream_input_output_match)
{
    auto memory_stream = make<AllocatingMemoryStream>();

    // Note: The bit stream only ever reads from/writes to the underlying stream in one byte chunks,
    // so testing with sizes that will not trigger a write will yield unexpected results.
    LittleEndianOutputBitStream bit_write_stream { MaybeOwned<Stream>(*memory_stream) };
    LittleEndianInputBitStream bit_read_stream { MaybeOwned<Stream>(*memory_stream) };

    // Test two mirrored chunks of a fully mirrored pattern to check that we are not dropping bits.
    {
        MUST(bit_write_stream.write_bits(0b1111u, 4));
        MUST(bit_write_stream.write_bits(0b1111u, 4));
        MUST(bit_write_stream.flush_buffer_to_stream());

        auto result = MUST(bit_read_stream.read_bits(4));
        EXPECT_EQ(0b1111u, result);
        result = MUST(bit_read_stream.read_bits(4));
        EXPECT_EQ(0b1111u, result);
    }
    {
        MUST(bit_write_stream.write_bits(0b0000u, 4));
        MUST(bit_write_stream.write_bits(0b0000u, 4));
        MUST(bit_write_stream.flush_buffer_to_stream());

        auto result = MUST(bit_read_stream.read_bits(4));
        EXPECT_EQ(0b0000u, result);
        result = MUST(bit_read_stream.read_bits(4));
        EXPECT_EQ(0b0000u, result);
    }

    // Test two mirrored chunks of a non-mirrored pattern to check that we are writing bits within a pattern in the correct order.
    {
        MUST(bit_write_stream.write_bits(0b1000u, 4));
        MUST(bit_write_stream.write_bits(0b1000u, 4));
        MUST(bit_write_stream.flush_buffer_to_stream());

        auto result = MUST(bit_read_stream.read_bits(4));
        EXPECT_EQ(0b1000u, result);
        result = MUST(bit_read_stream.read_bits(4));
        EXPECT_EQ(0b1000u, result);
    }

    // Test two different chunks to check that we are not confusing their order.
    {
        MUST(bit_write_stream.write_bits(0b1000u, 4));
        MUST(bit_write_stream.write_bits(0b0100u, 4));
        MUST(bit_write_stream.flush_buffer_to_stream());

        auto result = MUST(bit_read_stream.read_bits(4));
        EXPECT_EQ(0b1000u, result);
        result = MUST(bit_read_stream.read_bits(4));
        EXPECT_EQ(0b0100u, result);
    }

    // Test a pattern that spans multiple bytes.
    {
        MUST(bit_write_stream.write_bits(0b1101001000100001u, 16));
        MUST(bit_write_stream.flush_buffer_to_stream());

        auto result = MUST(bit_read_stream.read_bits(16));
        EXPECT_EQ(0b1101001000100001u, result);
    }
}

// Note: This does not do any checks on the internal representation, it just ensures that the behavior of the input and output streams match.
TEST_CASE(big_endian_bit_stream_input_output_match)
{
    auto memory_stream = make<AllocatingMemoryStream>();

    // Note: The bit stream only ever reads from/writes to the underlying stream in one byte chunks,
    // so testing with sizes that will not trigger a write will yield unexpected results.
    BigEndianOutputBitStream bit_write_stream { MaybeOwned<Stream>(*memory_stream) };
    BigEndianInputBitStream bit_read_stream { MaybeOwned<Stream>(*memory_stream) };

    // Test two mirrored chunks of a fully mirrored pattern to check that we are not dropping bits.
    {
        MUST(bit_write_stream.write_bits(0b1111u, 4));
        MUST(bit_write_stream.write_bits(0b1111u, 4));
        auto result = MUST(bit_read_stream.read_bits(4));
        EXPECT_EQ(0b1111u, result);
        result = MUST(bit_read_stream.read_bits(4));
        EXPECT_EQ(0b1111u, result);
    }
    {
        MUST(bit_write_stream.write_bits(0b0000u, 4));
        MUST(bit_write_stream.write_bits(0b0000u, 4));
        auto result = MUST(bit_read_stream.read_bits(4));
        EXPECT_EQ(0b0000u, result);
        result = MUST(bit_read_stream.read_bits(4));
        EXPECT_EQ(0b0000u, result);
    }

    // Test two mirrored chunks of a non-mirrored pattern to check that we are writing bits within a pattern in the correct order.
    {
        MUST(bit_write_stream.write_bits(0b1000u, 4));
        MUST(bit_write_stream.write_bits(0b1000u, 4));
        auto result = MUST(bit_read_stream.read_bits(4));
        EXPECT_EQ(0b1000u, result);
        result = MUST(bit_read_stream.read_bits(4));
        EXPECT_EQ(0b1000u, result);
    }

    // Test two different chunks to check that we are not confusing their order.
    {
        MUST(bit_write_stream.write_bits(0b1000u, 4));
        MUST(bit_write_stream.write_bits(0b0100u, 4));
        auto result = MUST(bit_read_stream.read_bits(4));
        EXPECT_EQ(0b1000u, result);
        result = MUST(bit_read_stream.read_bits(4));
        EXPECT_EQ(0b0100u, result);
    }

    // Test a pattern that spans multiple bytes.
    {
        MUST(bit_write_stream.write_bits(0b1101001000100001u, 16));
        auto result = MUST(bit_read_stream.read_bits(16));
        EXPECT_EQ(0b1101001000100001u, result);
    }
}

TEST_CASE(big_endian_read_some_empty_buffer_with_pending_byte)
{
    // Reading zero bytes must not index/slice an empty span, even when a
    // byte-aligned pending byte is buffered from a prior bit read.
    Array<u8, 1> const test_data { 0xA5 };
    auto memory_stream = make<FixedMemoryStream>(test_data);
    auto bit_stream = make<BigEndianInputBitStream>(move(memory_stream));

    // Leave a byte-aligned pending byte in the buffer.
    MUST(bit_stream->read_bits<u8>(3));

    Array<u8, 1> buffer {};
    auto result = MUST(bit_stream->read_some({ buffer.data(), 0 }));
    EXPECT_EQ(result.size(), 0u);

    // Sanity check that the pending byte is still intact afterwards.
    auto value = MUST(bit_stream->read_bits<u8>(5));
    EXPECT_EQ(value, 0b00101u);
}

TEST_CASE(big_endian_bits_until_next_byte_boundary)
{
    auto memory_stream = make<AllocatingMemoryStream>();
    BigEndianOutputBitStream bit_write_stream { MaybeOwned<Stream>(*memory_stream) };
    BigEndianInputBitStream bit_read_stream { MaybeOwned<Stream>(*memory_stream) };

    MUST(bit_write_stream.write_bits(0b1101001000100001u, 16));
    EXPECT(bit_read_stream.bits_until_next_byte_boundary() == 0);

    MUST(bit_read_stream.read_bit());
    EXPECT(bit_read_stream.bits_until_next_byte_boundary() == 7);

    MUST(bit_read_stream.read_bits<u8>(3));
    EXPECT(bit_read_stream.bits_until_next_byte_boundary() == 4);

    MUST(bit_read_stream.read_bits<u8>(4));
    EXPECT(bit_read_stream.bits_until_next_byte_boundary() == 0);
}

TEST_CASE(bit_reads_beyond_stream_limits)
{
    Array<u8, 1> const test_data { 0xFF };

    {
        auto memory_stream = make<FixedMemoryStream>(test_data);
        auto bit_stream = make<LittleEndianInputBitStream>(move(memory_stream), LittleEndianInputBitStream::UnsatisfiableReadBehavior::Reject);

        {
            auto result = TRY_OR_FAIL(bit_stream->read_bits<u8>(6));
            EXPECT_EQ(result, 0b111111);
        }

        {
            auto result = bit_stream->read_bits<u8>(6);
            EXPECT(result.is_error());
        }

        {
            auto result = bit_stream->read_bits<u8>(6);
            EXPECT(result.is_error());
        }
    }

    {
        // LittleEndianInputBitStream allows reading null bits beyond the original data
        // for compatibility purposes if enabled.
        auto memory_stream = make<FixedMemoryStream>(test_data);
        auto bit_stream = make<LittleEndianInputBitStream>(move(memory_stream), LittleEndianInputBitStream::UnsatisfiableReadBehavior::FillWithZero);

        {
            auto result = TRY_OR_FAIL(bit_stream->read_bits<u8>(6));
            EXPECT_EQ(result, 0b111111);
        }

        {
            auto result = TRY_OR_FAIL(bit_stream->read_bits<u8>(6));
            EXPECT_EQ(result, 0b000011);
        }

        {
            auto result = TRY_OR_FAIL(bit_stream->read_bits<u8>(6));
            EXPECT_EQ(result, 0b000000);
        }
    }

    {
        auto memory_stream = make<FixedMemoryStream>(test_data);
        auto bit_stream = make<BigEndianInputBitStream>(move(memory_stream));

        {
            auto result = TRY_OR_FAIL(bit_stream->read_bits<u8>(6));
            EXPECT_EQ(result, 0b111111);
        }

        {
            auto result = bit_stream->read_bits<u8>(6);
            EXPECT(result.is_error());
        }

        {
            auto result = bit_stream->read_bits<u8>(6);
            EXPECT(result.is_error());
        }
    }
}

RANDOMIZED_TEST_CASE(roundtrip_u8_little_endian)
{
    GEN(n, Gen::number_u64(NumericLimits<u8>::max()));

    auto memory_stream = make<AllocatingMemoryStream>();
    LittleEndianOutputBitStream sut_write { MaybeOwned<Stream>(*memory_stream) };
    LittleEndianInputBitStream sut_read { MaybeOwned<Stream>(*memory_stream) };

    MUST(sut_write.write_bits(n, 8));
    MUST(sut_write.flush_buffer_to_stream());
    auto result = MUST(sut_read.read_bits<u64>(8));

    EXPECT_EQ(result, n);
}

RANDOMIZED_TEST_CASE(roundtrip_u16_little_endian)
{
    GEN(n, Gen::number_u64(NumericLimits<u16>::max()));

    auto memory_stream = make<AllocatingMemoryStream>();
    LittleEndianOutputBitStream sut_write { MaybeOwned<Stream>(*memory_stream) };
    LittleEndianInputBitStream sut_read { MaybeOwned<Stream>(*memory_stream) };

    MUST(sut_write.write_bits(n, 16));
    MUST(sut_write.flush_buffer_to_stream());
    auto result = MUST(sut_read.read_bits<u64>(16));

    EXPECT_EQ(result, n);
}

RANDOMIZED_TEST_CASE(roundtrip_u32_little_endian)
{
    GEN(n, Gen::number_u64(NumericLimits<u32>::max()));

    auto memory_stream = make<AllocatingMemoryStream>();
    LittleEndianOutputBitStream sut_write { MaybeOwned<Stream>(*memory_stream) };
    LittleEndianInputBitStream sut_read { MaybeOwned<Stream>(*memory_stream) };

    MUST(sut_write.write_bits(n, 32));
    MUST(sut_write.flush_buffer_to_stream());
    auto result = MUST(sut_read.read_bits<u64>(32));

    EXPECT_EQ(result, n);
}

RANDOMIZED_TEST_CASE(roundtrip_u8_big_endian)
{
    GEN(n, Gen::number_u64(NumericLimits<u8>::max()));

    auto memory_stream = make<AllocatingMemoryStream>();
    BigEndianOutputBitStream sut_write { MaybeOwned<Stream>(*memory_stream) };
    BigEndianInputBitStream sut_read { MaybeOwned<Stream>(*memory_stream) };

    MUST(sut_write.write_bits(n, 8));
    auto result = MUST(sut_read.read_bits<u64>(8));

    EXPECT_EQ(result, n);
}

RANDOMIZED_TEST_CASE(roundtrip_u16_big_endian)
{
    GEN(n, Gen::number_u64(NumericLimits<u16>::max()));

    auto memory_stream = make<AllocatingMemoryStream>();
    BigEndianOutputBitStream sut_write { MaybeOwned<Stream>(*memory_stream) };
    BigEndianInputBitStream sut_read { MaybeOwned<Stream>(*memory_stream) };

    MUST(sut_write.write_bits(n, 16));
    auto result = MUST(sut_read.read_bits<u64>(16));

    EXPECT_EQ(result, n);
}

RANDOMIZED_TEST_CASE(roundtrip_u32_big_endian)
{
    GEN(n, Gen::number_u64(NumericLimits<u32>::max()));

    auto memory_stream = make<AllocatingMemoryStream>();
    BigEndianOutputBitStream sut_write { MaybeOwned<Stream>(*memory_stream) };
    BigEndianInputBitStream sut_read { MaybeOwned<Stream>(*memory_stream) };

    MUST(sut_write.write_bits(n, 32));
    auto result = MUST(sut_read.read_bits<u64>(32));

    EXPECT_EQ(result, n);
}
