#pragma once

#include "common/layout.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/render/TMesh.h"

namespace Toshi
{

// The water on a part of the terrain. The engine defines it inline. TWaterMeshHAL (TTerrainShaderD3D.dll) draws
// nothing: the terrain shader draws all water at once.
class TWaterMesh : public TMesh
{
public:
	TWaterMesh() = default;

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

	virtual bool Create(int type, const TVector3& position)
	{
		if (IsCreated())
			return true;
		m_iUnknown38 = 0;
		m_iType = type;
		m_oPosition = position;
		return Allocate() && TMesh::Create();
	}
	virtual bool ComputeHeightStream() = 0;
	virtual bool Allocate() = 0;
	virtual void Deallocate() = 0;

	using TMesh::Create;
	using TMesh::SetMaterial;
	using TMesh::SetShader;

protected:
	void OnDestroy() override { Deallocate(); }

	int m_iUnknown38 = 0;
	int m_iType = 0;
	TVector3 m_oPosition = TVector3(0.0f, 0.0f, 0.0f);
};

JPOG_ASSERT_SIZE(TWaterMesh, 0x4C);

} // namespace Toshi
