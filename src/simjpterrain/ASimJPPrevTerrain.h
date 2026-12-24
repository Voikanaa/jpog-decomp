#pragma once

#include "simjpterrain/ASimJPTerrain.h"

// The small terrain in the previews of islands (SimJPTerrain.dll), with other colours and no grass.
class ASimJPPrevTerrain : public ASimJPTerrain
{
public:
	ASimJPPrevTerrain();
	~ASimJPPrevTerrain() override;

	Toshi::TClass& GetClass() const override;
	void ComputeStrataBuffer(Toshi::TStrataFieldBuffer& buffer, unsigned int sectionX, unsigned int sectionZ,
	                         unsigned int, unsigned int) override;
	void ComputeShadowBuffer(Toshi::TShadowFieldBuffer& buffer, unsigned int sectionX, unsigned int sectionZ,
	                         unsigned int, unsigned int) override;
	unsigned int ComputeGrassMask(Toshi::TTerrainSection* section) override;
	void Create(unsigned int sectionsX, unsigned int sectionsZ, Toshi::TRenderInterface* renderer,
	            const char* name) override;

	SIMJPTERRAIN_DATA static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(ASimJPPrevTerrain, 0x6D0);
