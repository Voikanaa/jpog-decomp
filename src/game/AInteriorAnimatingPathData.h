#pragma once

#include "game/AAnimationStates.h"
#include "game/AInteriorSpecialPathData.h"
#include "toshi/kernel/containers/TQList.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/strings/TCStringPool.h"

class PPropertyValue;

// A path whose users stop to play an animation (SimJP.exe), such as shooting from a hunting platform.
class AInteriorAnimatingPathData : public AInteriorSpecialPathData
{
public:
	// One of the "Anim" sections of a list.
	class AAnimationItem : public Toshi::TQList<AAnimationItem>::TNode
	{
	public:
		enum Flags : unsigned char // our names
		{
			ANIMATION_NORMAL = 0x1, // for units that feel like this (AUnitComponent::AUserAestheticState)
			ANIMATION_GOOD = 0x2,
			ANIMATION_BAD = 0x4,
			ANIMATION_LOOPS = 0x8,
			ANIMATION_GOES_ON = 0x10 // when the unit leaves the path
		};

		OBJECT_ANIM_STATES m_eState = OBJECT_ANIM_SPECIAL; // our names
		Toshi::TPCString m_sStart;
		Toshi::TPCString m_asEnd[3]; // for each way to feel; it just stops without one
		signed char m_iWeight = 1;   // how often it is chosen
		unsigned char m_uiFlags = 0;
	};

	AInteriorAnimatingPathData();
	AInteriorAnimatingPathData(const AInteriorAnimatingPathData&) = delete;
	AInteriorAnimatingPathData& operator=(const AInteriorAnimatingPathData&) = delete;
	~AInteriorAnimatingPathData() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void Create(AUnitBuilding& building, const PProperties* properties, int network,
	            AInteriorNetworkNames::NetworkTypes type, int path, int numPaths) override;
	const Toshi::TClass& GetPathClass() override;

private:
	friend class AInteriorAnimatingPath;

	static constexpr int NUM_FACINGS = 4;

	enum AnimatingFlags : int // our names
	{
		ANIMATING_TURNS = 0x1,       // the user turns to the direction of the animation
		ANIMATING_MESSAGE_SENT = 0x2 // to the component. As this is of the type, all buildings share it
	};

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void LoadAnimationList(AUnitBuilding& building, Toshi::TQList<AAnimationItem>& animations,
	                       const PPropertyValue* value);

	Toshi::TPCString m_sUserEndAnim; // these three are not used
	OBJECT_ANIM_STATES m_eUserEndState = OBJECT_ANIM_SPECIAL;
	Toshi::TVector3 m_vUserEndFacing;
	float m_fUserEndSnapDist = 0.0f; // how far the user moves towards the facing at the start
	int m_iAnimatingFlags = 0;
	Toshi::TQList<AAnimationItem> m_oHeadAnimations;   // for the first in the queue
	Toshi::TQList<AAnimationItem> m_oQueuedAnimations; // for the others
	Toshi::TQList<AAnimationItem> m_oEntireAnimations; // while walking, too
	float m_fHeadChance = -1.0f;
	float m_fQueuedChance = -1.0f;
	float m_fEntireChance = -1.0f;
	float m_fStartDelay = 1.0f; // seconds for the turns
	float m_fEndDelay = 1.0f;
	// For each direction of the building.
	Toshi::TVector3 m_avStartFacing[NUM_FACINGS]; // during the animation
	Toshi::TVector3 m_avEndFacing[NUM_FACINGS];
	Toshi::TVector3 m_avFinishFacing[NUM_FACINGS]; // when the user walks on
	float m_fHeadTurnRate = 1.0f;
	float m_fQueuedTurnRate = 1.0f;
	float m_fStartMessageDelay = 0.0f;
	float m_fEndMessageDelay = 0.0f;
	float m_fTimeRatio = 0.5f; // how much of the way's time the user waits before it turns; our name
};

JPOG_ASSERT_SIZE(AInteriorAnimatingPathData, 0x134);
