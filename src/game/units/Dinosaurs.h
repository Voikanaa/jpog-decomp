#pragma once

// The species of dinosaurs (Units.dll). Each one has the state machines that say how it lives, and what its animations
// do at some moments; the units' files have the rest. The ones that Units.dll doesn't export are in the namespace jpog.

#include "game/AAnimationStates.h"
#include "game/AUnitDinosaur.h"
#include "game/DeclareClass.h"

#include <span>

namespace jpog
{

struct BehaviourFile
{
	static constexpr int CALLABLE = -1; // others call it

	const char* file; // in Data/Units/Win
	const char* name;
	int drive = CALLABLE;
};

void LoadBehaviours(const AUnit& unit, std::span<const BehaviourFile> files);

// What the species have in common; not a class of the original.
class DinosaurSpecies : public AUnitDinosaur
{
protected:
	// The animations of a fight to the death. The winner attacks, the loser dies.
	struct Fatality
	{
		const char* state;
		const char* attack;
		const char* death;
		const char* targetAttack;
		const char* targetDeath;
		float hitTime;
		float endTime;
	};

	void LoadSpeciesBehaviours(EGENERIC_BEHAVIOUR_TYPES type, std::span<const BehaviourFile> files);
	// Rips meat off at the frame of the animation, and swallows it when it chews. The locators are `prefix` + "st" and
	// "swld".
	void AddEatingBreakpoints(const char* prefix, const char* animation, int frame, float size, bool isBloody);
	void PlayHuntAnimation();
	AUnit* GetFoe(); // that it fights with
	bool IsFoeOf(const Toshi::TClass& species);
	bool IsFoeOfOwnSpecies();
	void SetFatality(const Fatality& fatality);
	AParam IsTargetRammable(float maxSize, bool includesVehicles); // only if it is a dinosaur up to the size
};

class AUnitAcro : public DinosaurSpecies
{
	JPOG_DECLARE_GAME_CLASS()

public:
	bool CanMusterAngryAttack() const override { return true; }
	AParam PlayPreHuntAnim(const AParams& params) override;

protected:
	bool OnCreate() override;
	void OnLoadBehaviour() override;
	void SetAnimBreakpoints() override;
};

class AUnitAllo : public DinosaurSpecies
{
	JPOG_DECLARE_GAME_CLASS()

public:
	bool CanMusterAngryAttack() const override { return true; }
	AParam PlayPreHuntAnim(const AParams& params) override;

protected:
	bool OnCreate() override;
	void OnLoadBehaviour() override;
	void SetAnimBreakpoints() override;
};

class AUnitAnky : public DinosaurSpecies
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AParam SetFatalityAnims(const AParams& params) override;
	AParam CanPerformFatality(const AParams& params) override;

protected:
	bool OnCreate() override;
	void OnLoadBehaviour() override;
};

class AUnitBrach : public DinosaurSpecies
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AParam ScaleDeathRadius(const AParams& params) override;
	AParam CanSneeze(const AParams& params) override;

protected:
	void OnLoadBehaviour() override;
};

class AUnitCamara : public DinosaurSpecies
{
	JPOG_DECLARE_GAME_CLASS()

protected:
	void OnLoadBehaviour() override;
};

class AUnitCarcha : public DinosaurSpecies
{
	JPOG_DECLARE_GAME_CLASS()

public:
	bool CanMusterAngryAttack() const override { return true; }

protected:
	bool OnCreate() override;
	void OnLoadBehaviour() override;
	void SetAnimBreakpoints() override;
};

class AUnitCory : public DinosaurSpecies
{
	JPOG_DECLARE_GAME_CLASS()

protected:
	void OnLoadBehaviour() override;
};

class AUnitDilopho : public DinosaurSpecies
{
	JPOG_DECLARE_GAME_CLASS()

protected:
	bool OnCreate() override;
	void OnLoadBehaviour() override;
};

class AUnitDryo : public DinosaurSpecies
{
	JPOG_DECLARE_GAME_CLASS()

protected:
	void OnLoadBehaviour() override;
};

class AUnitEdmont : public DinosaurSpecies
{
	JPOG_DECLARE_GAME_CLASS()

protected:
	void OnLoadBehaviour() override;
};

class AUnitGalli : public DinosaurSpecies
{
	JPOG_DECLARE_GAME_CLASS()

protected:
	void OnLoadBehaviour() override;
};

class AUnitHomalo : public DinosaurSpecies
{
	JPOG_DECLARE_GAME_CLASS()

protected:
	void OnLoadBehaviour() override;
};

class AUnitKentro : public DinosaurSpecies
{
	JPOG_DECLARE_GAME_CLASS()

protected:
	void OnLoadBehaviour() override;
};

class AUnitOurano : public DinosaurSpecies
{
	JPOG_DECLARE_GAME_CLASS()

protected:
	void OnLoadBehaviour() override;
};

class AUnitPachy : public DinosaurSpecies
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AParam SetFatalityAnims(const AParams& params) override;
	AParam CanPerformFatality(const AParams& params) override;
	AParam CanRamTarget(const AParams& params) override;

protected:
	bool OnCreate() override;
	void OnLoadBehaviour() override;
};

class AUnitPara : public DinosaurSpecies
{
	JPOG_DECLARE_GAME_CLASS()

protected:
	void OnLoadBehaviour() override;
};

class AUnitRaptor : public DinosaurSpecies
{
	JPOG_DECLARE_GAME_CLASS()

public:
	void GenSoundCallback(const AAnimBreakpoint* breakpoint) override;
	bool SetFenceShot(const Toshi::TVector3& position) override; // only while it jumps over a fence

protected:
	bool OnCreate() override;
	void OnLoadBehaviour() override;
	void SetAnimBreakpoints() override;
};

class AUnitSpino : public DinosaurSpecies
{
	JPOG_DECLARE_GAME_CLASS()

public:
	bool CanMusterAngryAttack() const override { return true; }
	AParam PlayPreHuntAnim(const AParams& params) override;
	AParam SetFatalityAnims(const AParams& params) override;
	AParam CanPerformFatality(const AParams& params) override;
	AParam CanAmbush(const AParams& params) override;

protected:
	bool OnCreate() override;
	void OnLoadBehaviour() override;
	void SetAnimBreakpoints() override;
	void OnAgeChange(EDINOAGECATEGORY from, EDINOAGECATEGORY to) override;
};

class AUnitSteg : public DinosaurSpecies
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AParam SetFatalityAnims(const AParams& params) override;
	AParam CanPerformFatality(const AParams& params) override;

protected:
	void OnLoadBehaviour() override;
};

class AUnitStyrac : public DinosaurSpecies
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AParam CanRamTarget(const AParams& params) override;

protected:
	void OnLoadBehaviour() override;
};

class AUnitToro : public DinosaurSpecies
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AParam SetFatalityAnims(const AParams& params) override;
	AParam CanPerformFatality(const AParams& params) override;
	AParam CanRamTarget(const AParams& params) override;

protected:
	void OnLoadBehaviour() override;
};

class AUnitTRex : public DinosaurSpecies
{
	JPOG_DECLARE_GAME_CLASS()

public:
	bool CanMusterAngryAttack() const override { return true; }
	AParam SetFatalityAnims(const AParams& params) override;
	AParam CanPerformFatality(const AParams& params) override;

protected:
	bool OnCreate() override;
	void OnLoadBehaviour() override;
	void SetAnimBreakpoints() override;
	void OnAgeChange(EDINOAGECATEGORY from, EDINOAGECATEGORY to) override;
};

class AUnitTricera : public DinosaurSpecies
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AParam SetFatalityAnims(const AParams& params) override;
	AParam CanPerformFatality(const AParams& params) override;
	AParam CanRamTarget(const AParams& params) override;

protected:
	bool OnCreate() override;
	void OnLoadBehaviour() override;
};

} // namespace jpog

class AUnitAlberto : public jpog::DinosaurSpecies
{
public:
	AUnitAlberto();
	~AUnitAlberto() override;

	JPOG_DECLARE_GAME_CLASS()

protected:
	bool OnCreate() override;
	void OnLoadBehaviour() override;
	void SetAnimBreakpoints() override;
};

class AUnitCerato : public jpog::DinosaurSpecies
{
public:
	AUnitCerato();
	~AUnitCerato() override;

	JPOG_DECLARE_GAME_CLASS()

protected:
	bool OnCreate() override;
	void OnLoadBehaviour() override;
	void SetAnimBreakpoints() override;
};

JPOG_ASSERT_SIZE(AUnitAlberto, 0x304);
