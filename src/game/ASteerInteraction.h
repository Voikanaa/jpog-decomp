#pragma once

#include "common/layout.h"
#include "game/ANamedAnimation.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/TRefCounted.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/math/TVector3.h"

class ASteer;
class ASteerInteractionNode;
class PProperties;

// Something that a unit does on its way, such as greeting another visitor (SimJP.exe). The unit's steer owns it.
class ASteerInteraction : public Toshi::TObject, public Toshi::TRefCounted
{
public:
	ASteerInteraction(ASteerInteractionNode* node, ASteer* steer); // the node can be null
	~ASteerInteraction() override;

	Toshi::TClass& GetClass() const override;

	virtual void Update(float time, ASteer* steer) = 0;
	virtual bool IsFinished(ASteer* steer) = 0;
	virtual void CancelInteraction(ASteer* steer);

	bool UpdateCheckFinished(float time, ASteer* steer); // true if it is over

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	ASteerInteractionNode* m_pNode;
};

JPOG_ASSERT_SIZE(ASteerInteraction, 12);

// A kind of interaction, which starts new ones.
class ASteerInteractionNode : public Toshi::TObject, public Toshi::TNodeList<ASteerInteractionNode>::TNode
{
public:
	ASteerInteractionNode();
	ASteerInteractionNode(const ASteerInteractionNode& other);
	~ASteerInteractionNode() override;

	Toshi::TClass& GetClass() const override;

	virtual bool Initialise(const PProperties* properties);
	virtual ASteerInteraction* CheckForNewInteraction(ASteer* steer); // null if the unit shouldn't do it now
	virtual void InteractionDestroyed(ASteerInteraction* interaction);

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(ASteerInteractionNode, 0x10);

// All kinds, from Data/IntnList.ini. The first ones are the most important.
class ASteerInteractionManager : public Toshi::TObject
{
public:
	ASteerInteractionManager();
	~ASteerInteractionManager() override;

	Toshi::TClass& GetClass() const override;

	bool Create();
	void Update(float time);
	// True if the unit has a new interaction.
	bool CheckForNewInteraction(ASteer* steer);
	bool CheckForNewInteractionAtRoadPoint(ASteer* steer);

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	using Nodes = Toshi::TNodeList<ASteerInteractionNode>;

	bool CheckForNewInteractionAux(Nodes& nodes, ASteer* steer);

	Nodes m_oAnywhere;
	float m_fCheckPeriod; // always 0
	float m_fTime;        // since the last check
	Nodes m_oAtRoadPoint;
};

JPOG_ASSERT_SIZE(ASteerInteractionManager, 0x2C);

// Stops a unit until somebody calls SetFinished.
class AManualInteraction : public ASteerInteraction
{
public:
	explicit AManualInteraction(ASteer* steer);
	~AManualInteraction() override;

	Toshi::TClass& GetClass() const override;

	void Update(float time, ASteer* steer) override;
	bool IsFinished(ASteer* steer) override;
	void CancelInteraction(ASteer* steer) override;

	bool IsUnitStopped(ASteer* steer); // or is it over
	void SetFinished();

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	bool m_bIsFinished;
};

JPOG_ASSERT_SIZE(AManualInteraction, 0x10);

// Turns to a direction and plays an animation once.
class ASingleAnimInteraction : public ASteerInteraction
{
public:
	// The unit first gets the speed, unless it is negative. The direction can be zero. The interaction isn't over
	// until some time after the animation.
	ASingleAnimInteraction(ASteerInteractionNode* node, ASteer* steer, ANamedAnimation animation, float speed,
	                       Toshi::TVector3 direction, float endDelay);
	~ASingleAnimInteraction() override;

	Toshi::TClass& GetClass() const override;

	void Update(float time, ASteer* steer) override;
	bool IsFinished(ASteer* steer) override;
	void CancelInteraction(ASteer* steer) override;

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	enum State : int // our names
	{
		STATE_TURNING,
		STATE_PLAYING,
		STATE_ENDING
	};

	ANamedAnimation m_oAnimation;
	float m_fSpeed;
	Toshi::TVector3 m_oDirection;
	State m_eState;
	float m_fEndDelay;
};

JPOG_ASSERT_SIZE(ASingleAnimInteraction, 0x30);
