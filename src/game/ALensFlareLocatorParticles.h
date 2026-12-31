#pragma once

#include "game/ALensFlareParticles.h"
#include "game/AUnitProxy.h"
#include "toshi/kernel/containers/TManagedPtr.h"

// The lights of a vehicle or helicopter, which move with it (SimJP.exe; only the name is exported).
class ALensFlareLocatorParticles : public ALensFlareParticles
{
public:
	ALensFlareLocatorParticles();
	~ALensFlareLocatorParticles() override;

	void Initialize() override;
	void Deinitialize() override;
	AUnit* GetOwner() override;
	bool Update(float deltaTime) override; // until the unit is gone
	virtual void AttachToUnit(AVisibleUnit& unit);

private:
	Toshi::TGFXFileInstanceObject* m_pModel;
	Toshi::TManagedPtr<AUnitProxy> m_pUnit;
};
