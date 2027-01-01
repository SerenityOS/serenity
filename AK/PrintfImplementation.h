/*
 * Copyright (c) 2018-2020, Andreas Kling <kling@serenityos.org>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <AK/Format.h>
#include <AK/StdLibExtras.h>
#include <AK/Types.h>
#include <stdarg.h>

#ifndef KERNEL
#    include <AK/Array.h>
#    include <AK/FloatingPoint.h>
#    include <AK/Math.h>
#    include <math.h>
#    include <wchar.h>
#endif

#ifdef AK_OS_SERENITY
extern "C" size_t strlen(char const*);
#else
#    include <string.h>
#endif

namespace PrintfImplementation {

template<typename PutChFunc, typename T, typename CharType>
ALWAYS_INLINE int print_hex(PutChFunc putch, CharType*& bufptr, T number, bool upper_case, bool alternate_form, bool left_pad, bool zero_pad, u32 field_width, bool has_precision, u32 precision)
{
    constexpr char const* printf_hex_digits_lower = "0123456789abcdef";
    constexpr char const* printf_hex_digits_upper = "0123456789ABCDEF";

    u32 digits = 0;
    for (T n = number; n > 0; n >>= 4)
        ++digits;
    if (digits == 0)
        digits = 1;

    bool not_zero = number != 0;

    char buf[16];
    char* p = buf;

    if (!(has_precision && precision == 0 && !not_zero)) {
        if (number == 0) {
            (*p++) = '0';
            if (precision > 0)
                precision--;
        } else {
            u8 shift_count = digits * 4;
            while (shift_count) {
                shift_count -= 4;
                (*p++) = upper_case
                    ? printf_hex_digits_upper[(number >> shift_count) & 0x0f]
                    : printf_hex_digits_lower[(number >> shift_count) & 0x0f];
                if (precision > 0)
                    precision--;
            }
        }
    }

    size_t numlen = p - buf;

    if (!field_width || field_width < (numlen + has_precision * precision + (alternate_form * 2 * not_zero)))
        field_width = numlen + has_precision * precision + alternate_form * 2 * not_zero;

    if ((zero_pad && !has_precision) && (alternate_form && not_zero)) {
        putch(bufptr, '0');
        putch(bufptr, 'x');
    }

    if (!left_pad) {
        for (unsigned i = 0; i < field_width - numlen - has_precision * precision - alternate_form * 2 * not_zero; ++i) {
            putch(bufptr, (zero_pad && !has_precision) ? '0' : ' ');
        }
    }

    if (!(zero_pad && !has_precision) && (alternate_form && not_zero)) {
        putch(bufptr, '0');
        putch(bufptr, 'x');
    }

    if (has_precision) {
        for (u32 i = 0; i < precision; ++i) {
            putch(bufptr, '0');
        }
    }

    for (unsigned i = 0; i < numlen; ++i) {
        putch(bufptr, buf[i]);
    }

    if (left_pad) {
        for (unsigned i = 0; i < field_width - numlen - has_precision * precision - alternate_form * 2 * not_zero; ++i) {
            putch(bufptr, ' ');
        }
    }

    return field_width;
}

template<typename PutChFunc, typename CharType>
ALWAYS_INLINE int print_decimal(PutChFunc putch, CharType*& bufptr, u64 number, bool sign, bool always_sign, bool left_pad, bool zero_pad, u32 field_width, bool has_precision, u32 precision)
{
    u64 divisor = 10000000000000000000LLU;
    char ch;
    char padding = 1;
    char buf[21];
    char* p = buf;

    if (!(has_precision && precision == 0 && number == 0)) {
        for (;;) {
            ch = '0' + (number / divisor);
            number %= divisor;
            if (ch != '0')
                padding = 0;
            if (!padding || divisor == 1) {
                *(p++) = ch;
                if (precision > 0)
                    precision--;
            }
            if (divisor == 1)
                break;
            divisor /= 10;
        }
    }

    size_t numlen = p - buf;

    if (!field_width || field_width < (numlen + has_precision * precision + (sign || always_sign)))
        field_width = numlen + has_precision * precision + (sign || always_sign);

    if ((zero_pad && !has_precision) && (sign || always_sign)) {
        putch(bufptr, sign ? '-' : '+');
    }

    if (!left_pad) {
        for (unsigned i = 0; i < field_width - numlen - has_precision * precision - (sign || always_sign); ++i) {
            putch(bufptr, (zero_pad && !has_precision) ? '0' : ' ');
        }
    }

    if (!(zero_pad && !has_precision) && (sign || always_sign)) {
        putch(bufptr, sign ? '-' : '+');
    }

    if (has_precision) {
        for (u32 i = 0; i < precision; ++i) {
            putch(bufptr, '0');
        }
    }

    for (unsigned i = 0; i < numlen; ++i) {
        putch(bufptr, buf[i]);
    }

    if (left_pad) {
        for (unsigned i = 0; i < field_width - numlen - has_precision * precision - (sign || always_sign); ++i) {
            putch(bufptr, ' ');
        }
    }

    return field_width;
}
#ifndef KERNEL
template<typename PutChFunc, typename CharType>
ALWAYS_INLINE u32 print_nan_and_inf(PutChFunc putch, CharType*& bufptr, long double number, bool sign, bool always_sign, bool left_pad, u32 field_width)
{
    u32 length = 0;

    bool nan = isnan(number);
    bool inf = isinf(number);

    if (nan || inf) {
        bool include_sign = sign || always_sign;
        u32 minimum_width = 3 + include_sign;
        auto padding_width = field_width > minimum_width ? field_width - minimum_width : 0;

        if (!left_pad) {
            for (unsigned i = 0; i < padding_width; i++)
                putch(bufptr, ' ');
            length += padding_width;
        }

        if (include_sign) {
            if (sign)
                putch(bufptr, '-');
            else
                putch(bufptr, '+');
            length++;
        }
        if (nan) {
            putch(bufptr, 'n');
            putch(bufptr, 'a');
            putch(bufptr, 'n');
        } else {
            putch(bufptr, 'i');
            putch(bufptr, 'n');
            putch(bufptr, 'f');
        }
        length += 3;

        if (left_pad) {
            for (unsigned i = 0; i < padding_width; i++)
                putch(bufptr, ' ');
            length += padding_width;
        }
    }
    return length;
}

template<typename PutChFunc, typename CharType>
ALWAYS_INLINE int print_double(PutChFunc putch, CharType*& bufptr, double number, bool always_sign, bool left_pad, bool zero_pad, u32 field_width, u32 precision, bool trailing_zeros)
{
    int length = 0;

    bool sign = signbit(number);

    length = print_nan_and_inf(putch, bufptr, number, sign, always_sign, left_pad, field_width);
    if (length > 0)
        return length;

    if (sign)
        number = -number;

    u32 whole_width = (field_width >= precision + 1) ? field_width - precision - 1 : 0;
    length = print_decimal(putch, bufptr, (i64)number, sign, always_sign, left_pad, zero_pad, whole_width, false, 1);
    if (precision > 0) {
        double fraction = number - (i64)number;

        for (u32 i = 0; i < precision; ++i)
            fraction = fraction * 10;

        i64 ifraction = fraction;

        if (trailing_zeros || ifraction > 0) {
            length++;
            putch(bufptr, '.');

            while (!trailing_zeros && ifraction % 10 == 0) {
                ifraction /= 10;
                precision--;
            }

            return length + print_decimal(putch, bufptr, ifraction, false, false, false, true, precision, false, 1);
        }
    }

    return length;
}

template<typename PutChFunc, typename CharType>
ALWAYS_INLINE int print_double_as_hex(PutChFunc putch, CharType*& bufptr, double number, bool always_sign, bool left_pad, bool zero_pad, u32 field_width, u32 precision)
{
    int length = 0;

    bool sign = signbit(number);

    length = print_nan_and_inf(putch, bufptr, number, sign, always_sign, left_pad, field_width);
    if (length > 0)
        return length;

    if (sign || always_sign) {
        if (sign)
            putch(bufptr, '-');
        else
            putch(bufptr, '+');
        length++;
    }

    if (left_pad || zero_pad) {
        dbgln("FIXME: Modifiers are unsupported with %a");
        (void)zero_pad;
        (void)precision;
    }

    auto extractor = FloatExtractor<f64>::from_float(number);

    if (extractor.exponent == 0 && extractor.mantissa == 0) {
        // FIXME: Maybe share the modifiers logic with print_nan_and_inf.
        putch(bufptr, '0');
        putch(bufptr, 'x');
        putch(bufptr, '0');
        putch(bufptr, 'p');
        putch(bufptr, '+');
        putch(bufptr, '0');
        length += 6;

        return length;
    }

    putch(bufptr, '0');
    putch(bufptr, 'x');
    putch(bufptr, '1');
    length += 3;

    if (extractor.mantissa != 0) {
        putch(bufptr, '.');
        length++;

        bool has_seen_non_zero = false;
        u32 first_trailing_zero = 0;
        for (u32 i = FloatExtractor<f64>::mantissa_bits; i > 0; i -= 4) {
            auto extracted = extractor.mantissa & (0xFul << (i - 4));

            if (!has_seen_non_zero) {
                if (extracted != 0)
                    has_seen_non_zero = true;
                continue;
            }

            if (extracted == 0) {
                first_trailing_zero = i;
                break;
            }
        }
        u32 mantissa_precision = (FloatExtractor<f64>::mantissa_bits - first_trailing_zero) / 4;

        auto without_right_zeroes = extractor.mantissa;
        while ((without_right_zeroes & 0xFu) == 0)
            without_right_zeroes >>= 4u;

        length += print_hex(putch, bufptr, without_right_zeroes, false, false, false, true, mantissa_precision, false, 0);
    }

    putch(bufptr, 'p');
    length++;

    auto unbiased_exponent = static_cast<i32>(extractor.exponent) - FloatExtractor<f64>::exponent_bias;
    length += print_decimal(putch, bufptr, abs(unbiased_exponent), unbiased_exponent < 0, true, false, false, 0, false, 0);

    return length;
}
#endif
template<typename PutChFunc, typename CharType>
ALWAYS_INLINE int print_octal_number(PutChFunc putch, CharType*& bufptr, u64 number, bool alternate_form, bool left_pad, bool zero_pad, u32 field_width, bool has_precision, u32 precision)
{
    u32 divisor = 134217728;
    char ch;
    char padding = 1;
    char buf[32];
    char* p = buf;

    if (alternate_form) {
        (*p++) = '0';
        if (precision > 0)
            precision--;
    }

    if (!(has_precision && precision == 0 && number == 0)) {
        for (;;) {
            ch = '0' + (number / divisor);
            number %= divisor;
            if (ch != '0')
                padding = 0;
            if (!padding || divisor == 1) {
                *(p++) = ch;
                if (precision > 0)
                    precision--;
            }
            if (divisor == 1)
                break;
            divisor /= 8;
        }
    }

    size_t numlen = p - buf;

    if (!field_width || field_width < (numlen + has_precision * precision))
        field_width = numlen + has_precision * precision;

    if (!left_pad) {
        for (unsigned i = 0; i < field_width - numlen - has_precision * precision; ++i) {
            putch(bufptr, (zero_pad && !has_precision) ? '0' : ' ');
        }
    }

    if (has_precision) {
        for (u32 i = 0; i < precision; ++i) {
            putch(bufptr, '0');
        }
    }

    for (unsigned i = 0; i < numlen; ++i) {
        putch(bufptr, buf[i]);
    }

    if (left_pad) {
        for (unsigned i = 0; i < field_width - numlen - has_precision * precision; ++i) {
            putch(bufptr, ' ');
        }
    }

    return field_width;
}

template<typename PutChFunc, typename T, typename CharType>
ALWAYS_INLINE int print_string(PutChFunc putch, CharType*& bufptr, T str, size_t len, bool left_pad, size_t field_width, bool dot, size_t precision, bool has_fraction)
{
    if (has_fraction)
        len = min(len, precision);

    if (!dot && (!field_width || field_width < len))
        field_width = len;

    if (has_fraction && !field_width)
        field_width = len;

    size_t pad_amount = field_width > len ? field_width - len : 0;

    if (!left_pad) {
        for (size_t i = 0; i < pad_amount; ++i)
            putch(bufptr, ' ');
    }
    for (size_t i = 0; i < min(len, field_width); ++i) {
        putch(bufptr, str[i]);
    }
    if (left_pad) {
        for (size_t i = 0; i < pad_amount; ++i)
            putch(bufptr, ' ');
    }
    return field_width;
}

template<typename PutChFunc, typename CharType>
ALWAYS_INLINE int print_signed_number(PutChFunc putch, CharType*& bufptr, i64 number, bool always_sign, bool left_pad, bool zero_pad, u32 field_width, bool has_precision, u32 precision)
{
    // FIXME: `0 - number` overflows if we are trying to negate the smallest possible value.
    return print_decimal(putch, bufptr, (number < 0) ? 0 - number : number, number < 0, always_sign, left_pad, zero_pad, field_width, has_precision, precision);
}

struct ModifierState {
    bool left_pad { false };
    bool zero_pad { false };
    bool dot { false };
    unsigned field_width { 0 };
    bool has_precision { false };
    unsigned precision { 6 };
    unsigned short_qualifiers { 0 }; // TODO: Unimplemented.
    unsigned long_qualifiers { 0 };
    bool intmax_qualifier { false };  // TODO: Unimplemented.
    bool ptrdiff_qualifier { false }; // TODO: Unimplemented.
    bool long_double_qualifier { false };
    bool size_qualifier { false }; // TODO: Unimplemented.
    bool alternate_form { 0 };
    bool always_sign { false };
};

template<typename PutChFunc, typename ArgumentListRefT, template<typename T, typename U = ArgumentListRefT> typename NextArgument, typename CharType = char>
struct PrintfImpl {
    ALWAYS_INLINE PrintfImpl(PutChFunc& putch, CharType*& bufptr, int const& nwritten)
        : m_bufptr(bufptr)
        , m_nwritten(nwritten)
        , m_putch(putch)
    {
    }

    ALWAYS_INLINE int format_s(ModifierState const& state, ArgumentListRefT ap) const
    {
        // FIXME: Narrow characters should be converted to wide characters on the fly and vice versa.
        // https://pubs.opengroup.org/onlinepubs/9699919799/functions/printf.html
        // https://pubs.opengroup.org/onlinepubs/9699919799/functions/wprintf.html
#ifndef KERNEL
        if (state.long_qualifiers) {
            wchar_t const* sp = NextArgument<wchar_t const*>()(ap);
            if (!sp)
                sp = L"(null)";
            return print_string(m_putch, m_bufptr, sp, wcslen(sp), state.left_pad, state.field_width, state.dot, state.precision, state.has_precision);
        }
#endif
        char const* sp = NextArgument<char const*>()(ap);
        if (!sp)
            sp = "(null)";
        return print_string(m_putch, m_bufptr, sp, strlen(sp), state.left_pad, state.field_width, state.dot, state.precision, state.has_precision);
    }
    ALWAYS_INLINE int format_d(ModifierState const& state, ArgumentListRefT ap) const
    {
        i64 number = [&]() -> i64 {
            if (state.long_qualifiers >= 2)
                return NextArgument<long long int>()(ap);
            if (state.long_qualifiers == 1)
                return NextArgument<long int>()(ap);
            return NextArgument<int>()(ap);
        }();

        return print_signed_number(m_putch, m_bufptr, number, state.always_sign, state.left_pad, state.zero_pad, state.field_width, state.has_precision, state.precision);
    }
    ALWAYS_INLINE int format_i(ModifierState const& state, ArgumentListRefT ap) const
    {
        return format_d(state, ap);
    }
    ALWAYS_INLINE int format_u(ModifierState const& state, ArgumentListRefT ap) const
    {
        u64 number = [&]() -> u64 {
            if (state.long_qualifiers >= 2)
                return NextArgument<unsigned long long int>()(ap);
            if (state.long_qualifiers == 1)
                return NextArgument<unsigned long int>()(ap);
            return NextArgument<unsigned int>()(ap);
        }();

        return print_decimal(m_putch, m_bufptr, number, false, false, state.left_pad, state.zero_pad, state.field_width, state.has_precision, state.precision);
    }
    ALWAYS_INLINE int format_Q(ModifierState const& state, ArgumentListRefT ap) const
    {
        return print_decimal(m_putch, m_bufptr, NextArgument<u64>()(ap), false, false, state.left_pad, state.zero_pad, state.field_width, state.has_precision, state.precision);
    }
    ALWAYS_INLINE int format_q(ModifierState const& state, ArgumentListRefT ap) const
    {
        return print_hex(m_putch, m_bufptr, NextArgument<u64>()(ap), false, false, state.left_pad, state.zero_pad, 16, false, 1);
    }
#ifndef KERNEL
    ALWAYS_INLINE int format_g(ModifierState const& state, ArgumentListRefT ap) const
    {
        u32 precision = state.precision == 0 ? 1 : state.precision;
        constexpr u32 max_precision = 18;

        if (precision > max_precision)
            precision = max_precision;

        auto format = [&](auto input) -> int {
#    if ARCH(X86_64)
            // x86 long double has the extra bits needed to get the last digits right.
            using T = long double;
#    else
            using T = double;
#    endif
            T number = static_cast<T>(input);

            bool sign = signbit(number);
            int length = print_nan_and_inf(m_putch, m_bufptr, static_cast<long double>(number), sign, state.always_sign, state.left_pad, state.field_width);

            if (length > 0)
                return length;

            auto power_of_ten = [](u32 n) { return AK::pow_int(static_cast<T>(10), n); };

            // Multiply by 10^power, in steps so the power itself never overflows.
            auto scale_by = [&](T value, int power) {
                while (power > 300) {
                    value *= power_of_ten(300);
                    power -= 300;
                }
                while (power < -300) {
                    value /= power_of_ten(300);
                    power += 300;
                }
                return power >= 0 ? value * power_of_ten(power) : value / power_of_ten(-power);
            };

            T const lower = power_of_ten(precision - 1);
            T const upper = power_of_ten(precision);
            int const last_digit = static_cast<int>(precision) - 1;

            int exponent = 0;
            T scaled = 0;

            if (number != 0) {
                T magnitude = AK::fabs(number);
                exponent = static_cast<int>(AK::floor(AK::log10(magnitude)));
                scaled = scale_by(magnitude, last_digit - exponent);

                // log10 can be off by one next to a power of ten.
                if (scaled < lower)
                    scaled = scale_by(magnitude, last_digit - --exponent);
                else if (scaled >= upper)
                    scaled = scale_by(magnitude, last_digit - ++exponent);
            }

            T rounded_digits = AK::rint(scaled);

            if (rounded_digits >= upper) {
                rounded_digits /= 10;
                ++exponent;
            }

            bool scientific = exponent < -4 || (exponent >= 0 && static_cast<u32>(exponent) >= precision);

            i64 digits_after_point = scientific
                ? static_cast<i64>(precision) - 1
                : static_cast<i64>(precision) - 1 - exponent;

            if (!isfinite(rounded_digits) || rounded_digits < 0 || rounded_digits >= static_cast<T>(1e18))
                return -1;

            u64 integer = static_cast<u64>(rounded_digits);
            char digits[max_precision];

            for (u32 i = precision; i > 0; --i) {
                digits[i - 1] = '0' + integer % 10;
                integer /= 10;
            }

            // The longest output is 25 characters: 19 for the digits and point, 6 for the exponent.
            // Small fixed numbers need at most 23.
            AK::Array<char, 32> output;
            size_t size = 0;
            auto add = [&](char c) { output[size++] = c; };

            int point_position = scientific ? 1 : exponent + 1;

            if (point_position <= 0) {
                add('0');
            } else {
                for (int i = 0; i < point_position; ++i)
                    add(static_cast<u32>(i) < precision ? digits[i] : '0');
            }

            if (digits_after_point > 0 || state.alternate_form) {
                add('.');
                size_t fraction_start = size;

                for (i64 i = 0; i < digits_after_point; ++i) {
                    i64 index = point_position + i;
                    add(index < 0 || index >= precision ? '0' : digits[index]);
                }

                if (!state.alternate_form) {
                    while (size > fraction_start && output[size - 1] == '0')
                        --size;

                    if (size == fraction_start)
                        --size;
                }
            }

            if (scientific) {
                add('e');
                add(exponent < 0 ? '-' : '+');

                auto append = [](char*& ptr, char ch) {
                    *ptr++ = ch;
                };

                char* exponent_start = output.data() + size;
                char* exponent_end = exponent_start;

                print_decimal(append, exponent_end, exponent < 0 ? -exponent : exponent, false, false, false, true, 2, false, 1);

                size += exponent_end - exponent_start;
            }

            bool show_sign = sign || state.always_sign;
            u32 output_length = size + show_sign;

            u32 padding = state.field_width > output_length
                ? state.field_width - output_length
                : 0;

            if (!state.left_pad && !state.zero_pad) {
                for (u32 i = 0; i < padding; ++i)
                    m_putch(m_bufptr, ' ');
            }

            if (show_sign)
                m_putch(m_bufptr, sign ? '-' : '+');

            if (!state.left_pad && state.zero_pad) {
                for (u32 i = 0; i < padding; ++i)
                    m_putch(m_bufptr, '0');
            }

            for (size_t i = 0; i < size; ++i)
                m_putch(m_bufptr, output[i]);

            if (state.left_pad) {
                for (u32 i = 0; i < padding; ++i)
                    m_putch(m_bufptr, ' ');
            }

            return output_length + padding;
        };

        if (state.long_double_qualifier)
            return format(NextArgument<long double>()(ap));

        return format(NextArgument<double>()(ap));
    }

    ALWAYS_INLINE int format_f(ModifierState const& state, ArgumentListRefT ap) const
    {
        if (state.long_double_qualifier)
            return print_double(m_putch, m_bufptr, NextArgument<long double>()(ap), state.always_sign, state.left_pad, state.zero_pad, state.field_width, state.precision, true);
        return print_double(m_putch, m_bufptr, NextArgument<double>()(ap), state.always_sign, state.left_pad, state.zero_pad, state.field_width, state.precision, true);
    }
    ALWAYS_INLINE int format_a(ModifierState const& state, ArgumentListRefT ap) const
    {
        return print_double_as_hex(m_putch, m_bufptr, NextArgument<double>()(ap), state.always_sign, state.left_pad, state.zero_pad, state.field_width, state.precision);
    }
#endif
    ALWAYS_INLINE int format_o(ModifierState const& state, ArgumentListRefT ap) const
    {
        return print_octal_number(m_putch, m_bufptr, NextArgument<u32>()(ap), state.alternate_form, state.left_pad, state.zero_pad, state.field_width, state.has_precision, state.precision);
    }
    ALWAYS_INLINE int format_unsigned_hex(ModifierState const& state, ArgumentListRefT ap, bool uppercase) const
    {
        u64 number = [&]() -> u64 {
            if (state.long_qualifiers >= 2)
                return NextArgument<unsigned long long int>()(ap);
            if (state.long_qualifiers == 1)
                return NextArgument<unsigned long int>()(ap);
            return NextArgument<unsigned int>()(ap);
        }();

        return print_hex(m_putch, m_bufptr, number, uppercase, state.alternate_form, state.left_pad, state.zero_pad, state.field_width, state.has_precision, state.precision);
    }
    ALWAYS_INLINE int format_x(ModifierState const& state, ArgumentListRefT ap) const
    {
        return format_unsigned_hex(state, ap, false);
    }
    ALWAYS_INLINE int format_X(ModifierState const& state, ArgumentListRefT ap) const
    {
        return format_unsigned_hex(state, ap, true);
    }
    ALWAYS_INLINE int format_n(ModifierState const&, ArgumentListRefT ap) const
    {
        *NextArgument<int*>()(ap) = m_nwritten;
        return 0;
    }
    ALWAYS_INLINE int format_p(ModifierState const&, ArgumentListRefT ap) const
    {
        return print_hex(m_putch, m_bufptr, NextArgument<FlatPtr>()(ap), false, true, false, true, 8, false, 1);
    }
    ALWAYS_INLINE int format_P(ModifierState const&, ArgumentListRefT ap) const
    {
        return print_hex(m_putch, m_bufptr, NextArgument<FlatPtr>()(ap), true, true, false, true, 8, false, 1);
    }
    ALWAYS_INLINE int format_percent(ModifierState const&, ArgumentListRefT) const
    {
        m_putch(m_bufptr, '%');
        return 1;
    }
    ALWAYS_INLINE int format_c(ModifierState const& state, ArgumentListRefT ap) const
    {
        char c = NextArgument<int>()(ap);
        return print_string(m_putch, m_bufptr, &c, 1, state.left_pad, state.field_width, state.dot, state.precision, state.has_precision);
    }
    ALWAYS_INLINE int format_unrecognized(CharType format_op, CharType const* fmt, ModifierState const&, ArgumentListRefT) const
    {
        dbgln("printf_internal: Unimplemented format specifier {} (fmt: {})", format_op, fmt);
        return 0;
    }

protected:
    CharType*& m_bufptr;
    int const& m_nwritten;
    PutChFunc& m_putch;
};

template<typename T, typename V>
struct VaArgNextArgument {
    ALWAYS_INLINE T operator()(V ap) const
    {
#ifdef AK_OS_WINDOWS
        // GCC on msys2 complains about the type of ap,
        // so let's force the compiler to believe it's a
        // va_list.
        return va_arg((va_list&)ap, T);
#else
        return va_arg(ap, T);
#endif
    }
};

#define PRINTF_IMPL_DELEGATE_TO_IMPL(c)    \
    case *#c:                              \
        ret += impl.format_##c(state, ap); \
        break;

template<typename PutChFunc, template<typename T, typename U, template<typename X, typename Y> typename V, typename C = char> typename Impl = PrintfImpl, typename ArgumentListT = va_list, template<typename T, typename V = decltype(declval<ArgumentListT&>())> typename NextArgument = VaArgNextArgument, typename CharType = char>
ALWAYS_INLINE int printf_internal(PutChFunc putch, IdentityType<CharType>* buffer, CharType const*& fmt, ArgumentListT ap)
{
    int ret = 0;
    CharType* bufptr = buffer;

    Impl<PutChFunc, ArgumentListT&, NextArgument, CharType> impl { putch, bufptr, ret };

    for (CharType const* p = fmt; *p; ++p) {
        ModifierState state;
        if (*p == '%' && *(p + 1)) {
        one_more:
            ++p;
            if (*p == '.') {
                state.dot = true;
                state.has_precision = true;
                state.precision = 0;
                if (*(p + 1))
                    goto one_more;
            }
            if (*p == '-') {
                state.left_pad = true;
                if (*(p + 1))
                    goto one_more;
            }
            if (*p == '+') {
                state.always_sign = true;
                if (*(p + 1))
                    goto one_more;
            }
            if (!state.zero_pad && !state.field_width && !state.dot && *p == '0') {
                state.zero_pad = true;
                if (*(p + 1))
                    goto one_more;
            }
            if (*p >= '0' && *p <= '9') {
                if (!state.dot) {
                    state.field_width *= 10;
                    state.field_width += *p - '0';
                    if (*(p + 1))
                        goto one_more;
                } else {
                    state.precision *= 10;
                    state.precision += *p - '0';
                    if (*(p + 1))
                        goto one_more;
                }
            }
            if (*p == '*') {
                if (state.dot) {
                    state.zero_pad = true;
                    state.precision = NextArgument<int>()(ap);
                } else {
                    state.field_width = NextArgument<int>()(ap);
                }

                if (*(p + 1))
                    goto one_more;
            }
            if (*p == 'h') {
                ++state.short_qualifiers;
                if (*(p + 1))
                    goto one_more;
            }
            if (*p == 'l') {
                ++state.long_qualifiers;
                if (*(p + 1))
                    goto one_more;
            }
            if (*p == 'j') {
                state.intmax_qualifier = true;
                if (*(p + 1))
                    goto one_more;
            }
            if (*p == 't') {
                state.ptrdiff_qualifier = true;
                if (*(p + 1))
                    goto one_more;
            }
            if (*p == 'L') {
                state.long_double_qualifier = true;
                if (*(p + 1))
                    goto one_more;
            }
            if (*p == 'z') {
                state.size_qualifier = true;
                if (*(p + 1))
                    goto one_more;
            }
            if (*p == '#') {
                state.alternate_form = true;
                if (*(p + 1))
                    goto one_more;
            }
            switch (*p) {
            case '%':
                ret += impl.format_percent(state, ap);
                break;

                PRINTF_IMPL_DELEGATE_TO_IMPL(P);
                PRINTF_IMPL_DELEGATE_TO_IMPL(Q);
                PRINTF_IMPL_DELEGATE_TO_IMPL(X);
                PRINTF_IMPL_DELEGATE_TO_IMPL(c);
                PRINTF_IMPL_DELEGATE_TO_IMPL(d);
#ifndef KERNEL
                PRINTF_IMPL_DELEGATE_TO_IMPL(f);
                PRINTF_IMPL_DELEGATE_TO_IMPL(g);
                PRINTF_IMPL_DELEGATE_TO_IMPL(a);
#endif
                PRINTF_IMPL_DELEGATE_TO_IMPL(i);
                PRINTF_IMPL_DELEGATE_TO_IMPL(n);
                PRINTF_IMPL_DELEGATE_TO_IMPL(o);
                PRINTF_IMPL_DELEGATE_TO_IMPL(p);
                PRINTF_IMPL_DELEGATE_TO_IMPL(q);
                PRINTF_IMPL_DELEGATE_TO_IMPL(s);
                PRINTF_IMPL_DELEGATE_TO_IMPL(u);
                PRINTF_IMPL_DELEGATE_TO_IMPL(x);
            default:
                ret += impl.format_unrecognized(*p, fmt, state, ap);
                break;
            }
        } else {
            putch(bufptr, *p);
            ++ret;
        }
    }
    return ret;
}

#undef PRINTF_IMPL_DELEGATE_TO_IMPL

}

using PrintfImplementation::printf_internal;
