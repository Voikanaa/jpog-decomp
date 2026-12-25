#pragma once

#include "toshi/kernel/TObject.h"

namespace Toshi
{
class TVector2;
} // namespace Toshi

// A place on a safari track (SimJP.exe). Not written yet: only what finished code uses.
class ASafariPoint : public Toshi::TObject
{
public:
	ASafariPoint();

	void SetPos(Toshi::TVector2& position);
	void BuildDecals();
	void Destroy(); // also deletes it
};
