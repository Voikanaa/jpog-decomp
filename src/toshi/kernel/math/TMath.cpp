#include "toshi/kernel/math/TMath.h"

#include <bit>
#include <cmath>
#include <cstdint>

namespace Toshi
{

const float TMath::PI = 3.14159274f;
const float TMath::HALF_PI = 1.57079637f;
const float TMath::TWO_PI = 6.28318548f;
const float TMath::ONEOVER_PI = 0.318309873f;
const float TMath::ONEOVERTWO_PI = 0.159154937f;
const float TMath::E = 2.71828175f;
const float TMath::SQRT_TWO = 1.41421354f;
const float TMath::ONEOVER_SQRT_TWO = 0.707106769f;
const float TMath::MINFLOAT = 1.17549435e-38f;
const float TMath::MAXFLOAT = 3.40282347e+38f;
const float TMath::FLOATEPSILON = 1.1920929e-07f;
const int TMath::MININT = INT32_MIN;
const int TMath::MAXINT = INT32_MAX;
const unsigned int TMath::MAXUINT = UINT32_MAX;
const char TMath::MAXCCHAR = 127;
const unsigned short TMath::MAXWCHAR = 0xFFFF;

namespace
{

// Precision note: during gameplay the x87 FPU runs at 24-bit precision, because the renderer
// creates its Direct3D 8 device without D3DCREATE_FPU_PRESERVE. Every add, subtract, multiply,
// divide and square root therefore rounds to float, which is exactly what plain float
// arithmetic does. The exceptions are the x87 transcendental instructions (fsin, fcos, fptan,
// fpatan), which ignore the precision setting, and the CRT functions (pow, log, exp, ...), which
// switch to 53-bit internally. Both produce an unrounded result that is rounded to float once.

// Unbiased exponent of a float's bit pattern; the int helpers below use the exponent of the
// value converted to float as a fast floor(log2(x)).
int FloatExponent(float value)
{
	return (std::bit_cast<int32_t>(value) >> 23) - 127;
}

// value * factor rounded to float once, like an x87 `fild` (exact) followed by `fmul` at 24-bit
// precision; float(value) * factor would round twice. The product of a 32-bit integer and a
// 24-bit mantissa fits exactly in 64 bits.
float MultiplyRounded(int32_t value, float factor)
{
	int exponent = 0;
	const float mantissa = std::frexp(factor, &exponent);
	const auto mantissaBits = static_cast<int64_t>(std::ldexp(mantissa, 24));
	return std::ldexp(static_cast<float>(static_cast<int64_t>(value) * mantissaBits), exponent - 24);
}

} // namespace

// The original rounds with the x87 `fist` instruction under the default round-to-nearest-even
// mode, then corrects by the sign of the remainder; for values within int range that is
// exactly floor/ceil/trunc.

namespace
{

// fist: the nearest integer in the current rounding mode; out of int range, and for NaN, the
// integer indefinite (INT_MIN).
int FistNearest(float value)
{
	if (!(value >= -2147483648.0f && value < 2147483648.0f))
		return INT32_MIN;
	return static_cast<int>(std::nearbyint(value));
}

} // namespace

// The nearest integer, corrected by the sign of the difference from it (as the bits of a float):
// the same as floor and ceil in int range. Out of range the indefinite gets corrected too, so
// FloorToInt(-inf) is INT_MAX and CeilToInt(+inf) INT_MIN + 1, as in the original.
int TSTDCALL TMath::FloorToInt(float value)
{
	const int nearest = FistNearest(value);
	const uint32_t difference = std::bit_cast<uint32_t>(value - static_cast<float>(nearest));
	return static_cast<int>(static_cast<uint32_t>(nearest) - (difference > 0x80000000u ? 1u : 0u));
}

int TSTDCALL TMath::CeilToInt(float value)
{
	const int nearest = FistNearest(value);
	const int32_t difference = std::bit_cast<int32_t>(value - static_cast<float>(nearest));
	return static_cast<int>(static_cast<uint32_t>(nearest) + (difference > 0 ? 1u : 0u));
}

int TSTDCALL TMath::TruncToInt(float value)
{
	// The indefinite out of range, as the original (a plain conversion is undefined there).
	if (!(value >= -2147483648.0f && value < 2147483648.0f))
		return INT32_MIN;
	return static_cast<int>(value);
}

int TSTDCALL TMath::RoundToInt(float value)
{
	return FistNearest(value);
}

int TSTDCALL TMath::FloatToInt(float value)
{
	return static_cast<int>(std::lrint(value));
}

int TSTDCALL TMath::FloatToIntRaw(float value)
{
	return std::bit_cast<int32_t>(value);
}

float TSTDCALL TMath::IntToFloat(int value)
{
	return static_cast<float>(value);
}

float TSTDCALL TMath::IntToFloatRaw(int value)
{
	return std::bit_cast<float>(value);
}

float TSTDCALL TMath::Floor(float value)
{
	return static_cast<float>(FloorToInt(value));
}

float TSTDCALL TMath::Ceil(float value)
{
	return static_cast<float>(CeilToInt(value));
}

float TSTDCALL TMath::Trunc(float value)
{
	return static_cast<float>(TruncToInt(value));
}

float TSTDCALL TMath::Round(float value)
{
	return static_cast<float>(RoundToInt(value));
}

// Previous representable float towards zero (for positive values).
float TSTDCALL TMath::ShrinkFloat(float value)
{
	return std::bit_cast<float>(std::bit_cast<int32_t>(value) - 1);
}

int TSTDCALL TMath::Abs(int value)
{
	// Wraps for INT_MIN like the original (cdq/xor/sub).
	return value < 0 ? static_cast<int>(0u - static_cast<uint32_t>(value)) : value;
}

unsigned int TSTDCALL TMath::Abs(unsigned int value)
{
	// The original treats the argument as signed.
	return static_cast<unsigned int>(Abs(static_cast<int>(value)));
}

int TSTDCALL TMath::Sign(int value)
{
	return value > 0 ? 1 : (value < 0 ? -1 : 0);
}

int TSTDCALL TMath::FastMod(int value, int powerOfTwo)
{
	return value & static_cast<int>(static_cast<unsigned int>(powerOfTwo) - 1);
}

int TSTDCALL TMath::BitShiftMod(int value, int shift)
{
	shift &= 31;
	return value - ((value >> shift) << shift);
}

int TSTDCALL TMath::IntLog2(int value)
{
	return FloatExponent(static_cast<float>(value));
}

int TSTDCALL TMath::IntLog2Up(int value)
{
	return IntLog2(static_cast<int>(static_cast<uint32_t>(value) * 2u - 1u));
}

int TSTDCALL TMath::RoundDownPow2(int value)
{
	return 1 << (IntLog2(value) & 31);
}

int TSTDCALL TMath::RoundUpPow2(int value)
{
	return 1 << (IntLog2Up(value) & 31);
}

void TSTDCALL TMath::Clip(int& value, int min, int max)
{
	if (value > max)
		value = max;
	else if (value < min)
		value = min;
}

float TSTDCALL TMath::Abs(float value)
{
	return std::fabs(value);
}

float TSTDCALL TMath::Sign(float value)
{
	// Written so that NaN yields 1.0, matching the original's unordered x87 compare.
	if (!(value <= 0.0f))
		return 1.0f;
	if (value < 0.0f)
		return -1.0f;
	return 0.0f;
}

bool TSTDCALL TMath::IsNaN(float value)
{
	return std::isnan(value);
}

bool TSTDCALL TMath::IsFinite(float value)
{
	return std::isfinite(value);
}

// NaN becomes `min`, as in the original.
void TSTDCALL TMath::Clip(float& value, float min, float max)
{
	if (value > max)
		value = max;
	else if (!(value >= min))
		value = min;
}

float TSTDCALL TMath::LERP(float from, float to, float t)
{
	return to * t + (1.0f - t) * from;
}

float TSTDCALL TMath::DecrMinf(float value, float decrement, float min)
{
	const float result = value - decrement;
	return result >= min ? result : min;
}

float TSTDCALL TMath::IncrMaxf(float value, float increment, float max)
{
	const float result = value + increment;
	return result > max ? max : result;
}

float TSTDCALL TMath::Sqrt(float value)
{
	return std::sqrt(value);
}

TMath& TMath::operator=(const TMath&)
{
	return *this;
}

float TSTDCALL TMath::RSqrt(float value)
{
	return 1.0f / std::sqrt(value);
}

float TSTDCALL TMath::Sin(float angle)
{
	return static_cast<float>(std::sin(static_cast<double>(angle)));
}

float TSTDCALL TMath::Cos(float angle)
{
	return static_cast<float>(std::cos(static_cast<double>(angle)));
}

void TSTDCALL TMath::SinCos(float angle, float& sin, float& cos)
{
	sin = Sin(angle);
	cos = Cos(angle);
}

float TSTDCALL TMath::Tan(float angle)
{
	return static_cast<float>(std::tan(static_cast<double>(angle)));
}

// The following call the double-precision CRT functions, as the original does.

float TSTDCALL TMath::ATan(float value)
{
	return static_cast<float>(std::atan(static_cast<double>(value)));
}

float TSTDCALL TMath::ATan2(float y, float x)
{
	return static_cast<float>(std::atan2(static_cast<double>(y), static_cast<double>(x)));
}

float TSTDCALL TMath::ASin(float value)
{
	return static_cast<float>(std::asin(static_cast<double>(value)));
}

float TSTDCALL TMath::ACos(float value)
{
	return static_cast<float>(std::acos(static_cast<double>(value)));
}

float TSTDCALL TMath::Exp(float value)
{
	return static_cast<float>(std::exp(static_cast<double>(value)));
}

float TSTDCALL TMath::Log(float value)
{
	return static_cast<float>(std::log(static_cast<double>(value)));
}

float TSTDCALL TMath::Pow(float base, float exponent)
{
	return static_cast<float>(std::pow(static_cast<double>(base), static_cast<double>(exponent)));
}

namespace
{

// The conversion that the original has here. It shifts the top 32 bits of the mantissa by 31 - exponent, of which the
// processor only uses the lowest 5 bits. So a number that is too large for an int gives a wrong one.
std::uint32_t TruncateLikeOriginal(double value)
{
	const auto bits = std::bit_cast<std::uint64_t>(value);
	const auto exponent = static_cast<std::uint32_t>(bits >> 52) & 0x7FF;
	if (exponent < 0x3FF)
		return 0;
	const std::uint32_t mantissa = static_cast<std::uint32_t>(bits >> 21) | 0x80000000;
	const std::uint32_t magnitude = mantissa >> ((0x41E - exponent) & 31);
	return bits >> 63 != 0 ? 0 - magnitude : magnitude;
}

} // namespace

// Fast pow approximation that interpolates the float bit pattern linearly in log2 space:
// bits(result) = bits(base) * exponent + bits(1.0f) * (1 - exponent).
// Quirk `approx-pow`: the result is useless if it is out of range: for 0 and an exponent above 3 it is not a number.
float TSTDCALL TMath::ApproxPow(float base, float exponent)
{
	constexpr float ONE_BITS = 1065353216.0f; // std::bit_cast<int32_t>(1.0f)
	const float bits = MultiplyRounded(std::bit_cast<int32_t>(base), exponent) + (1.0f - exponent) * ONE_BITS;
	return std::bit_cast<float>(TruncateLikeOriginal(bits));
}

float TSTDCALL TMath::FMod(float value, float divisor)
{
	return static_cast<float>(std::fmod(static_cast<double>(value), static_cast<double>(divisor)));
}

float TSTDCALL TMath::DegToRad(float degrees)
{
	return PI * (1.0f / 180.0f) * degrees;
}

float TSTDCALL TMath::RadToDeg(float radians)
{
	return 180.0f / PI * radians;
}

// Wraps an angle into [-PI, PI].
void TSTDCALL TMath::NormaliseAngle(float& angle)
{
	// fmod of two floats is exact, so the float overload matches the original's double call.
	if (angle > PI)
		angle = std::fmod(angle + PI, TWO_PI) - PI;
	else if (angle < -PI)
		angle = std::fmod(angle - PI, TWO_PI) + PI;
}

// Shortest signed difference from `from` to `to`, for angles in [-PI, PI].
float TSTDCALL TMath::GetAngleDifference(float from, float to)
{
	const float difference = to - from;
	if (std::fabs(difference) > PI)
	{
		const float wrapped = TWO_PI - std::fabs(difference);
		return difference > 0.0f ? -wrapped : wrapped;
	}
	return difference;
}

// Difference from `from` to `to` going in the requested direction.
float TSTDCALL TMath::GetDirectedAngleDifference(float from, float to, bool positive)
{
	const float difference = to - from;
	if ((difference >= 0.0f) == positive)
		return difference;

	const float wrapped = TWO_PI - std::fabs(difference);
	return difference > 0.0f ? -wrapped : wrapped;
}

// Interpolates along the shorter arc between two angles.
float TSTDCALL TMath::LERPAngle(float from, float to, float t)
{
	const float distance = std::fabs(to - from);
	if (distance > PI)
	{
		float step = (TWO_PI - distance) * t;
		if (to >= from)
			step = -step;

		float result = from + step;
		NormaliseAngle(result);
		return result;
	}
	return LERP(from, to, t);
}

float TSTDCALL TMath::Bias(float bias, float t)
{
	// The original caches 1 / log(0.5) in a float on first use.
	static const float s_invLogHalf = static_cast<float>(1.0 / std::log(0.5));
	const float exponent = static_cast<float>(s_invLogHalf * std::log(static_cast<double>(bias)));
	return static_cast<float>(std::pow(static_cast<double>(t), static_cast<double>(exponent)));
}

float TSTDCALL TMath::Gain(float gain, float t)
{
	if (t < 0.5f)
		return 0.5f * Bias(1.0f - gain, t + t);

	return -0.5f * Bias(1.0f - gain, 2.0f - (t + t)) + 1.0f;
}

float TSTDCALL TMath::Gain075(float t)
{
	// log(1 - 0.75) / log(0.5), cached in floats like the original.
	static const float s_exponent = static_cast<float>(std::log(0.25)) * static_cast<float>(1.0 / std::log(0.5));

	if (t < 0.5f)
		return 0.5f * static_cast<float>(std::pow(static_cast<double>(t + t), static_cast<double>(s_exponent)));

	return -0.5f * static_cast<float>(std::pow(static_cast<double>(2.0f - (t + t)), static_cast<double>(s_exponent))) +
	       1.0f;
}

#if defined(_M_IX86)
// clang-format off
unsigned short TSTDCALL TMath::GetFPUControlWord()
{
	unsigned short controlWord;
	__asm { fnstcw controlWord }
	return controlWord;
}

void TSTDCALL TMath::SetFPUControlWord(unsigned short controlWord)
{
	__asm { fldcw controlWord }
}
// clang-format on
#else
namespace
{
unsigned short s_controlWord = 0x027F; // x87 default: 53-bit precision, round to nearest, all masked
}

unsigned short TSTDCALL TMath::GetFPUControlWord()
{
	return s_controlWord;
}

void TSTDCALL TMath::SetFPUControlWord(unsigned short controlWord)
{
	s_controlWord = controlWord;
}
#endif

} // namespace Toshi
