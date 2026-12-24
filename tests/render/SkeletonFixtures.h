#pragma once

// A made up skeleton, as it is in the model files.

#include "render/GameFiles.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/render/TSkeleton.h"

#include <cstdint>
#include <cstring>

namespace jpog::test
{

inline constexpr std::uint32_t kBase = 0x12345600;

inline void AppendName(Bytes& bytes, const char* name)
{
	char buffer[16] = {};
	buffer[0] = static_cast<char>(std::strlen(name));
	std::memcpy(buffer + 1, name, std::strlen(name));
	Append(bytes, buffer);
}

struct SkeletonOptions
{
	std::int16_t iFirstParent = -1;
	std::int16_t iManualBones = 1;
	std::uint16_t uiKeyIndex = 1;
	std::uint32_t uiBones = kBase + 0x40;
	std::uint16_t uiKeys = 2;
	const char* boneNames[3] = {"Root", "Neck", "Hat"};
	const char* sequenceNames[2] = {"turn", "Nod"};
};

// Three bones in a row along x, one apart, of which the last is manual. "turn" loops and moves and turns
// the first bone; "Nod" is an overlay that plays once and only turns the second one.
inline Bytes MakeSkeleton(const SkeletonOptions& options = {})
{
	constexpr std::uint32_t kSequences = 0x40 + 3 * 0xB0;
	Bytes bytes;
	Append(bytes, std::int32_t{0});
	for (const std::int16_t value :
	     {std::int16_t{3}, options.iManualBones, std::int16_t{2}, std::int16_t{2}, std::int16_t{0}, std::int16_t{0}})
		Append(bytes, value);
	for (int i = 0; i < 10; ++i)
		Append(bytes, std::uint32_t{0});
	Append(bytes, options.uiBones);
	Append(bytes, kBase + kSequences);
	for (std::int16_t i = 0; i < 3; ++i)
	{
		Toshi::TMatrix44 transform, inverse;
		transform.Identity();
		inverse.Identity();
		transform.SetTranslate(Toshi::TVector3(static_cast<float>(i), 0.0f, 0.0f));
		inverse.SetTranslate(Toshi::TVector3(static_cast<float>(-i), 0.0f, 0.0f));
		Append(bytes, Toshi::TQuaternion(0.0f, 0.0f, 0.0f, 1.0f));
		Append(bytes, transform);
		Append(bytes, inverse);
		AppendName(bytes, options.boneNames[i]);
		Append(bytes, i == 0 ? options.iFirstParent : static_cast<std::int16_t>(i - 1));
		Append(bytes, static_cast<std::uint16_t>(i == 2));
		Append(bytes, Toshi::TVector3(i == 0 ? 0.0f : 1.0f, 0.0f, 0.0f));
	}

	constexpr std::uint32_t kKeysSize = 4 + 2 * 8;
	constexpr std::uint32_t kSequenceSize = 0x20 + 3 * 4 + 3 * kKeysSize;
	constexpr std::uint32_t kFirst = kSequences + 2 * 4;
	Append(bytes, kBase + kFirst);
	Append(bytes, kBase + kFirst + kSequenceSize);
	for (std::uint32_t i = 0; i < 2; ++i)
	{
		const std::uint32_t start = kFirst + i * kSequenceSize;
		AppendName(bytes, options.sequenceNames[i]);
		Append(bytes, i); // overlay
		Append(bytes, i); // once
		Append(bytes, std::uint32_t{3});
		Append(bytes, 2.0f);
		for (std::uint32_t bone = 0; bone < 3; ++bone)
			Append(bytes, kBase + start + 0x2C + bone * kKeysSize);
		for (std::uint32_t bone = 0; bone < 3; ++bone)
		{
			const bool animated = bone == i;
			Append(bytes, static_cast<std::uint16_t>(i == 1 ? (animated ? 0 : 2) : (animated ? 1 : 0)));
			Append(bytes, options.uiKeys);
			for (std::uint16_t key = 0; key < 2; ++key)
			{
				const auto index = static_cast<std::uint16_t>(animated ? key * options.uiKeyIndex : 0);
				Append(bytes, static_cast<float>(key) * 2.0f);
				Append(bytes, index);
				Append(bytes, index);
			}
		}
	}
	const auto size = static_cast<std::int32_t>(bytes.size());
	std::memcpy(bytes.data(), &size, sizeof(size));
	return bytes;
}

inline Toshi::TSkeleton* LoadSkeleton(const Bytes& bytes)
{
	return jpog::SkeletonLoader::Load(bytes.data(), static_cast<int>(bytes.size()), kBase, 2, 2);
}

} // namespace jpog::test
