#pragma once

#include "game/ANamedAnimation.h"
#include "game/ASteerInteraction.h"

// A kind of interaction that visitors of a busy park start by chance (SimJP.exe).
class AVisitorInteractionNode : public ASteerInteractionNode
{
public:
	AVisitorInteractionNode();
	AVisitorInteractionNode(const AVisitorInteractionNode& other);
	~AVisitorInteractionNode() override;

	Toshi::TClass& GetClass() const override;
	bool Initialise(const PProperties* properties) override;
	void InteractionDestroyed(ASteerInteraction* interaction) override;

	static Toshi::TClass m_sClass;

protected:
	virtual bool ShouldCreateNewInteraction(ASteer* steer);
	virtual void HaveCreatedNewInteraction();

	// Our names, mostly after the file's.
	ANamedAnimation m_oAnimation;
	int m_iMaxInstances = 0;      // 0 for any number
	float m_fSpawnPeriod = -1.0f; // at least between two; negative for none
	float m_fSpawnChance = 0.0f;  // in a park with twice as many visitors as m_iLowPopulation
	int m_iAllowedWeather = -1;   // a bit for each weather; negative for any
	float m_fDesiredSpeed = 0.0f; // of the visitor during the interaction
	float m_fCheckTime = 0.0f;    // of the last check; it isn't used, and takes the place of "CheckPeriod"
	int m_iLowPopulation = 10;    // nobody does it with so few visitors
	int m_iNumInstances = 0;      // now
	float m_fLastSpawnTime = 0.0f;
	int m_iUnused = 0;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};
JPOG_ASSERT_SIZE(AVisitorInteractionNode, 0x44);

// A visitor looks at a dinosaur that is near and plays the animation. The original doesn't export this class.
class AVisitorDinoAnimInteractionNode : public AVisitorInteractionNode
{
public:
	Toshi::TClass& GetClass() const override;
	ASteerInteraction* CheckForNewInteraction(ASteer* steer) override;

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

// A visitor plays the animation. The original doesn't export this class.
class ASingleVisitorAnimInteractionNode : public AVisitorInteractionNode
{
public:
	Toshi::TClass& GetClass() const override;
	ASteerInteraction* CheckForNewInteraction(ASteer* steer) override;

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};
