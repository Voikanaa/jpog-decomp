#pragma once

#include <bit>
#include <cmath>
#include <cstdint>

// How the original's terrain code turns a float into an integer. A plain conversion is undefined in C++ for NaN and for
// values out of range, and x86 and ARM differ there, so these give the original's result everywhere.
namespace jpog
{

// fistp with truncation into 64 bits, keeping the low half: NaN and values out of range give the
// integer indefinite, whose low half is 0.
inline unsigned int TruncateLow32(float value)
{
	const double truncated = std::trunc(static_cast<double>(value));
	if (!(truncated >= -9223372036854775808.0 && truncated < 9223372036854775808.0))
		return 0;
	return static_cast<unsigned int>(static_cast<int64_t>(truncated));
}

// The original's inlined truncation through the bits of the double: 0 below 1 in magnitude, and
// for magnitudes of 2^31 and more the mantissa shifted modulo 32 (NaN and infinity included).
inline int TruncateThroughDouble(float value)
{
	const uint64_t bits = std::bit_cast<uint64_t>(static_cast<double>(value));
	const uint32_t high = static_cast<uint32_t>(bits >> 32);
	const uint32_t low = static_cast<uint32_t>(bits);
	const uint32_t exponent = (high >> 20) & 0x7FF;
	if (exponent < 0x3FF)
		return 0;
	uint32_t result = ((high << 11) | (low >> 21) | 0x80000000u) >> ((0x41Eu - exponent) & 0x1F);
	if (static_cast<int32_t>(high) < 0)
		result = 0u - result;
	return static_cast<int>(result);
}

} // namespace jpog
