#pragma once

#include "common/layout.h"
#include "toshi/render/TRenderContext.h"

namespace Toshi
{

class TRenderD3DInterface;

// The render context of the Direct3D 8 renderer (TRenderD3DInterface.dll).
class TRenderContextD3D : public TRenderContext
{
public:
	explicit TRenderContextD3D(TRenderD3DInterface& renderer);
	~TRenderContextD3D() override;

	// Computes the projection and the view and guard planes if they changed, and sets the matrices.
	void Update() override;

	TRenderD3DInterface& GetRenderer();
	TMatrix44& GetViewProjectionMatrix();

private:
	void ComputePerspectiveProjection();
	void ComputePerspectiveFrustum();
	void ComputeOrthographicProjection();
	void ComputeOrthographicFrustum();
	void SetRenderMatrices();

	TMatrix44 m_oProjection; // from view to clip coordinates
};

JPOG_ASSERT_SIZE(TRenderContextD3D, 0x4C4);

} // namespace Toshi
