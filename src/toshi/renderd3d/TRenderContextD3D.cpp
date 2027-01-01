#include "toshi/renderd3d/TRenderContextD3D.h"

#include "toshi/kernel/math/TVector4.h"
#include "toshi/renderd3d/Direct3D8.h"
#include "toshi/renderd3d/TRenderD3DInterface.h"

#include <algorithm>

namespace Toshi
{

TRenderContextD3D::TRenderContextD3D(TRenderD3DInterface& renderer) : TRenderContext(renderer)
{
}

TRenderContextD3D::~TRenderContextD3D() = default;

TRenderD3DInterface& TRenderContextD3D::GetRenderer()
{
	return static_cast<TRenderD3DInterface&>(TRenderContext::GetRenderer());
}

TMatrix44& TRenderContextD3D::GetViewProjectionMatrix()
{
	return m_oProjection;
}

void TRenderContextD3D::Update()
{
	// Quirk `context-dirty`: the original never clears the dirty flag here, so it computes everything each time.
	if (IsDirty())
	{
		if (GetProjType() == 0)
		{
			ComputePerspectiveProjection();
			ComputePerspectiveFrustum();
		}
		else
		{
			ComputeOrthographicProjection();
			ComputeOrthographicFrustum();
		}
	}
	SetRenderMatrices();
}

void TRenderContextD3D::ComputePerspectiveProjection()
{
	const VIEWPORTPARAMS& viewport = GetViewportParameters();
	const PROJECTIONPARAMS& projection = GetProjectionParameters();
	const float depth = projection.fFarClip - projection.fNearClip;
	m_oProjection = TMatrix44((projection.fProjX * 2.0f) / viewport.fWidth, 0.0f, 0.0f, 0.0f, //
	                          0.0f, -((projection.fProjY * 2.0f) / viewport.fHeight), 0.0f, 0.0f,
	                          (projection.fCentreX * 2.0f) / viewport.fWidth + -1.0f,
	                          1.0f - (2.0f * projection.fCentreY) / viewport.fHeight, projection.fFarClip / depth, 1.0f,
	                          0.0f, 0.0f, -(projection.fNearClip * projection.fFarClip) / depth, 0.0f);
}

void TRenderContextD3D::ComputePerspectiveFrustum()
{
	const VIEWPORTPARAMS& viewport = GetViewportParameters();
	const PROJECTIONPARAMS& projection = GetProjectionParameters();
	// The corners of the picture at a distance of 1.
	const float left = -projection.fCentreX * (1.0f / projection.fProjX);
	const float right = (1.0f / projection.fProjX) * (viewport.fWidth - projection.fCentreX);
	const float top = -projection.fCentreY * (1.0f / projection.fProjY);
	const float bottom = (1.0f / projection.fProjY) * (viewport.fHeight - projection.fCentreY);
	const TVector4 topLeft(left, top, 1.0f, 0.0f);
	const TVector4 topRight(right, top, 1.0f, 0.0f);
	const TVector4 bottomLeft(left, bottom, 1.0f, 0.0f);
	const TVector4 bottomRight(right, bottom, 1.0f, 0.0f);
	m_aViewPlanes[0].AsVector4().CrossProduct(topLeft, bottomLeft);
	m_aViewPlanes[1].AsVector4().CrossProduct(bottomRight, topRight);
	m_aViewPlanes[2].AsVector4().CrossProduct(topRight, topLeft);
	m_aViewPlanes[3].AsVector4().CrossProduct(bottomLeft, bottomRight);
	for (int i = 0; i < 4; ++i)
		m_aViewPlanes[i].AsNormal().Normalise();
	m_aViewPlanes[4].Set(0.0f, 0.0f, -1.0f, -projection.fNearClip);
	m_aViewPlanes[5].Set(0.0f, 0.0f, 1.0f, projection.fFarClip);
	std::copy_n(m_aViewPlanes, 6, m_aGuardPlanes);
}

void TRenderContextD3D::ComputeOrthographicProjection()
{
	const VIEWPORTPARAMS& viewport = GetViewportParameters();
	const PROJECTIONPARAMS& projection = GetProjectionParameters();
	const float depth = projection.fFarClip - projection.fNearClip;
	m_oProjection =
	    TMatrix44((projection.fProjX * 2.0f) / viewport.fWidth, 0.0f, 0.0f, 0.0f,     //
	              0.0f, -((projection.fProjY * 2.0f) / viewport.fHeight), 0.0f, 0.0f, //
	              0.0f, 0.0f, 1.0f / depth, 0.0f, (projection.fCentreX * 2.0f) / viewport.fWidth + -1.0f,
	              1.0f - (2.0f * projection.fCentreY) / viewport.fHeight, -projection.fNearClip / depth, 1.0f);
}

void TRenderContextD3D::ComputeOrthographicFrustum()
{
	const VIEWPORTPARAMS& viewport = GetViewportParameters();
	const PROJECTIONPARAMS& projection = GetProjectionParameters();
	const float scaleX = 1.0f / projection.fProjX;
	const float scaleY = 1.0f / projection.fProjY;
	m_aViewPlanes[0].Set(-1.0f, 0.0f, 0.0f, projection.fCentreX * scaleX);
	m_aViewPlanes[1].Set(1.0f, 0.0f, 0.0f, scaleX * (viewport.fWidth - projection.fCentreX));
	m_aViewPlanes[2].Set(0.0f, -1.0f, 0.0f, projection.fCentreY * scaleY);
	m_aViewPlanes[3].Set(0.0f, 1.0f, 0.0f, scaleY * (viewport.fHeight - projection.fCentreY));
	m_aViewPlanes[4].Set(0.0f, 0.0f, -1.0f, -projection.fNearClip);
	m_aViewPlanes[5].Set(0.0f, 0.0f, 1.0f, projection.fFarClip);
	std::copy_n(m_aViewPlanes, 6, m_aGuardPlanes);
}

void TRenderContextD3D::SetRenderMatrices()
{
	IDirect3DDevice8* device = GetRenderer().GetD3DDevice();
	device->SetTransform(D3DTS_VIEW, reinterpret_cast<const D3DMATRIX*>(&TMatrix44::IDENTITY));
	device->SetTransform(D3DTS_PROJECTION, reinterpret_cast<const D3DMATRIX*>(&m_oProjection));
}

} // namespace Toshi
