#pragma once

#include "game/ACollider2D.h"
#include "game/ATrigger.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/containers/TArray.h"

class ALensFlareParticles;

// An area of the map, whose edges can be shown by lights (SimJP.exe). It never happens by itself: missions ask what is
// inside.
class AAreaTrigger : public ATrigger
{
public:
	AAreaTrigger();
	AAreaTrigger(const AAreaTrigger&) = delete;
	AAreaTrigger& operator=(const AAreaTrigger&) = delete;
	~AAreaTrigger() override;

	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;

	void SetTriggerArea(Toshi::TVector2* corners, int count); // four, as ACollider2D takes them; also hides it
	const Toshi::TVector2& GetTriggerPosition(const int& corner);
	bool IsPositionInArea(const Toshi::TVector2& position);
	void SetVisible(bool isVisible);
	bool IsVisible() const;
	void SetTargetPos(const Toshi::TVector2& position); // where the player should go
	const Toshi::TVector2& GetTargetPos() const;

protected:
	bool IsConditionMet(float time) override;
	void DestroyParticles();
	void AddEdge(ALensFlareParticles* particles, const Toshi::TVector2& start, const Toshi::TVector2& end);

	Toshi::TArray<ALensFlareParticles*> m_apEdges; // our names, up to the end
	ACollider2D m_oArea;
	Toshi::TVector2 m_vTargetPos;

	JPOG_DECLARE_GAME_CLASS()

private:
	friend class AMission;

	ACollider2D& GetAreaTrigger();
	void SetTargetPosToCenterOfArea();

	static const float sm_cfLightHeight;
	static const float sm_cfMetersPerLight;
	static const float sm_cfLightSize; // not used
};
JPOG_ASSERT_SIZE(AAreaTrigger, 0x94);
