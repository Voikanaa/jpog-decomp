#pragma once

#include "game/ANamedAnimation.h"
#include "game/ASteerInteraction.h"
#include "toshi/kernel/math/TVector3.h"

class ARoadPoint;

// A unit goes to the thing next to the road, turns as it does and plays an animation (SimJP.exe).
class ARoadAddonInteraction : public ASteerInteraction
{
public:
	// The unit stops `forwardDistance` in front of the thing.
	ARoadAddonInteraction(ASteerInteractionNode* node, ASteer* steer, ARoadPoint* point, ANamedAnimation animation,
	                      bool isLooped, float forwardDistance);
	~ARoadAddonInteraction() override;

	Toshi::TClass& GetClass() const override;
	void Update(float time, ASteer* steer) override;
	bool IsFinished(ASteer* steer) override;

	static Toshi::TClass m_sClass;

protected:
	void CancelInteraction(ASteer* steer) override;

	enum State : int // our names
	{
		STATE_APPROACHING,
		STATE_PLAYING,
		STATE_FINISHED
	};

	State m_eState;
	ANamedAnimation m_oAnimation;
	bool m_bIsLooped;
	Toshi::TVector3 m_oPosition;
	Toshi::TVector3 m_oDirection;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};
JPOG_ASSERT_SIZE(ARoadAddonInteraction, 0x38);

// A visitor sits on a bench until it has rested.
class ARoadRestAddonInteraction : public ARoadAddonInteraction
{
public:
	ARoadRestAddonInteraction(ASteerInteractionNode* node, ASteer* steer, ARoadPoint* point, ANamedAnimation animation,
	                          bool isLooped, float forwardDistance);
	~ARoadRestAddonInteraction() override;

	Toshi::TClass& GetClass() const override;
	void Update(float time, ASteer* steer) override;

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	float m_fFinalFatigue; // enough to stand up
};
JPOG_ASSERT_SIZE(ARoadRestAddonInteraction, 0x3C);

// Tired visitors sit on benches in dry weather, one on each.
class ARoadRestAddonInteractionNode : public ASteerInteractionNode
{
public:
	ARoadRestAddonInteractionNode();
	ARoadRestAddonInteractionNode(const ARoadRestAddonInteractionNode& other);
	~ARoadRestAddonInteractionNode() override;

	Toshi::TClass& GetClass() const override;
	bool Initialise(const PProperties* properties) override;
	ASteerInteraction* CheckForNewInteraction(ASteer* steer) override;

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	ANamedAnimation m_oAnimation;
	float m_fForwardDistance;
};
JPOG_ASSERT_SIZE(ARoadRestAddonInteractionNode, 0x20);
