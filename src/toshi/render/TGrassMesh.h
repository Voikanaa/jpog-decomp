#pragma once

#include "common/layout.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/render/TMesh.h"

namespace Toshi
{

// The grass on 16 x 16 elements of the terrain. The engine defines it inline; the terrain makes them and
// TGrassMeshHAL (TTerrainShaderD3D.dll) draws them.
class TGrassMesh : public TMesh
{
public:
	TGrassMesh() = default;

	bool Validate() override
	{
		if (IsValid())
			return true;
		if (ComputeHeightStream())
			return TMesh::Validate();
		Invalidate();
		return false;
	}
	void Invalidate() override { TMesh::Invalidate(); }

	// `type` is always 0: only that is drawn. (Our name.)
	virtual bool Create(int type, const TVector3& position)
	{
		if (IsCreated())
			return true;
		m_iUnknown38 = 0;
		m_iType = type;
		m_oPosition = position;
		return Allocate() && TMesh::Create();
	}
	// Puts the grass onto the terrain.
	virtual bool ComputeHeightStream() = 0;

	using TMesh::Create;
	using TMesh::SetMaterial;
	using TMesh::SetShader;

protected:
	void OnDestroy() override { Deallocate(); }
	virtual bool Allocate() = 0;
	virtual void Deallocate() = 0;

	int m_iUnknown38 = 0;
	int m_iType = 0;
	TVector3 m_oPosition = TVector3(0.0f, 0.0f, 0.0f); // the corner with the lowest x and z
};

JPOG_ASSERT_SIZE(TGrassMesh, 0x4C);

} // namespace Toshi
