#pragma once

namespace Toshi
{
class TMaterial;
class TVector3;
} // namespace Toshi

// What the player has selected on the terrain (SimJP.exe). Not written yet: only what finished code uses.
class ATerrainSelection
{
public:
	enum eUIRot : int // our name
	{
		UIROT_0
	};

	// A square picture on the ground, for one frame.
	void AddUIFootPrint(unsigned int x, unsigned int z, eUIRot rotation, float halfWidth, const Toshi::TVector3& colour,
	                    Toshi::TMaterial* material);
	void RefreshTerrainObjects(); // after a change of the terrain's height
};
