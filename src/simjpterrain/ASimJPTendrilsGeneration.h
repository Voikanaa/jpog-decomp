#pragma once

#include "common/layout.h"

// The ridges that run down from a mountain and branch out (SimJPTerrain.dll).
class ASimJPTendrilsGeneration
{
public:
	// A ridge and those that branch off at its end.
	class ASimJPSingleTendril
	{
	public:
		// A ridge ends in one branch, or, with the probability `branchChance`, in up to `maxBranches`.
		// `branchesLeft` limits the branches of the branches, `depth` how often it branches.
		ASimJPSingleTendril(float x, float y, float directionX, float directionY, float branchChance, int branchesLeft,
		                    int maxBranches, float spread, int depth, float lengthScale);
		ASimJPSingleTendril(const ASimJPSingleTendril& other);
		~ASimJPSingleTendril();
		ASimJPSingleTendril& operator=(const ASimJPSingleTendril& other);

		// All branches, then the ridge itself, then null.
		ASimJPSingleTendril* GetNext();
		void ResetTraversal();

		float m_fX;
		float m_fY;
		float m_fDirectionX;
		float m_fDirectionY;
		float m_fLength;

	private:
		short m_sBranches;
		ASimJPSingleTendril** m_ppBranches;
		short m_sNextBranch;
		bool m_bVisited;
	};

	ASimJPTendrilsGeneration(short count, float branchChance, int branchesLeft, int maxBranches, float unused,
	                         float lengthScale, int depth, float spread);
	ASimJPTendrilsGeneration(const ASimJPTendrilsGeneration&) = delete;
	~ASimJPTendrilsGeneration();
	ASimJPTendrilsGeneration& operator=(const ASimJPTendrilsGeneration& other);

	// Scales all ridges so that they fit into the square from -1 to 1.
	void Normalize();
	int GetNumberOfTendrils();
	ASimJPSingleTendril* GetTendril(int index);

private:
	ASimJPSingleTendril** m_ppTendrils;
	short m_sTendrils;
};

JPOG_ASSERT_SIZE(ASimJPTendrilsGeneration, 8);
JPOG_ASSERT_SIZE(ASimJPTendrilsGeneration::ASimJPSingleTendril, 0x20);
