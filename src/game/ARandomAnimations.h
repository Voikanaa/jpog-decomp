#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "game/AAnimationStates.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TNodeList.h"

namespace Toshi
{
class TCString;
} // namespace Toshi

class AAnimatableObject;

// Plays animations of an object from time to time (SimJP.exe), such as a dinosaur's swinging tail.
class ARandomAnimations : public Toshi::TObject
{
public:
	class ARANode : public Toshi::TNodeList<ARANode>::TNode
	{
	public:
		// The animation starts again after a random time between both.
		ARANode(unsigned int id, OBJECT_ANIM_STATES state, float minTime, float maxTime);
		ARANode(const ARANode&) = delete;
		ARANode& operator=(const ARANode& other); // stays in its list
		~ARANode();

		void Update(AAnimatableObject& object, float deltaTime);
		void SetNew(unsigned int id, OBJECT_ANIM_STATES state, float minTime, float maxTime);
		bool IsEqual(unsigned int id, OBJECT_ANIM_STATES state);
		void SetValues(float minTime, float maxTime);

	private:
		void ResetTime();

		float m_fMinTime; // in seconds
		float m_fMaxTime;
		float m_fWaitTime;
		float m_fElapsedTime;
		unsigned int m_uiID;
		OBJECT_ANIM_STATES m_eState;
	};

	explicit ARandomAnimations(AAnimatableObject& object);
	ARandomAnimations(const ARandomAnimations&) = delete;
	ARandomAnimations& operator=(const ARandomAnimations&) = delete;
	~ARandomAnimations() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	// Changes the times if it is there already.
	void AddAnimation(const Toshi::TCString& name, OBJECT_ANIM_STATES state, float minTime, float maxTime);
	void Update(float deltaTime);
	void Clear();

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TNodeList<ARANode> m_oAnimations;
	Toshi::TNodeList<ARANode> m_oFreeNodes;
	AAnimatableObject& m_oObject;
};

JPOG_ASSERT_SIZE(ARandomAnimations::ARANode, 0x24);
JPOG_ASSERT_SIZE(ARandomAnimations, 0x28);
