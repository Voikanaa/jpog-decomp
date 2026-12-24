#include "toshi/render/TRenderContext.h"

#include "toshi/kernel/math/TAABox.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TSphere.h"
#include "toshi/render/TRenderInterface.h"

#include <algorithm>
#include <cmath>

namespace Toshi
{

namespace
{

constexpr int PLANE_COUNT = 6;

void TransformPlanes(TPlane* results, const TMatrix44& matrix, const TPlane* planes)
{
	for (int i = 0; i < PLANE_COUNT; ++i)
		TMatrix44::TransformPlaneOrthogonal(results[i], matrix, planes[i]);
}

} // namespace

TRenderContext::TRenderContext(TRenderInterface& renderer)
    : m_pRenderer(&renderer), m_iFlags(FLAG_DIRTY | FLAG_NEEDS_WORLD_MODEL | FLAG_NEEDS_VIEW_MODEL), m_iClipFlags(0x3F),
      m_iGuardFlags(0), m_eProjType(static_cast<PROJTYPE>(0)),
      m_oViewportParams{0.0f, 0.0f, 640.0f, 480.0f, 0.0f, 1.0f}, m_pSkeletonInstance(nullptr),
      m_oAmbientColour(0.0f, 0.0f, 0.0f, 0.0f), m_oFogColour(1.0f, 1.0f, 1.0f, 0.0f), m_fFogStart(10.0f),
      m_fFogEnd(1000.0f), m_oSun(1.28f, 1.0f), m_oAtmosphere(2.0f, 1.7f, 2.25f, 0.5f, -0.2f)
{
	if (const TRenderAdapter::Mode::Device* device = renderer.GetCurrentDevice())
	{
		m_oViewportParams.fWidth = static_cast<float>(device->GetMode()->GetWidth());
		m_oViewportParams.fHeight = static_cast<float>(device->GetMode()->GetHeight());
	}
	// An angle of view of 90 degrees.
	const float halfAngle = TMath::PI * (1.0f / 180.0f) * 90.0f * 0.5f;
	const float projection = static_cast<float>(1.0 / std::tan(static_cast<double>(halfAngle)));
	m_oProjParams.fCentreX = 0.5f * m_oViewportParams.fWidth;
	m_oProjParams.fCentreY = 0.5f * m_oViewportParams.fHeight;
	m_oProjParams.fProjX = projection * m_oProjParams.fCentreY;
	m_oProjParams.fProjY = m_oProjParams.fProjX;
	m_oProjParams.fNearClip = 1.0f;
	m_oProjParams.fFarClip = 1000.0f;
	m_oModelView.Identity();
	m_oWorldView.Identity();
}

TRenderContext::~TRenderContext() = default;

void TRenderContext::SetModelViewMatrix(const TMatrix44& matrix)
{
	m_oModelView = matrix;
	m_iFlags &= ~(FLAG_HAS_MODEL_WORLD | FLAG_UNKNOWN10);
	m_iFlags |= FLAG_NEEDS_WORLD_MODEL | FLAG_NEEDS_VIEW_MODEL;
}

void TRenderContext::SetWorldViewMatrix(const TMatrix44& matrix)
{
	m_oWorldView = matrix;
	m_iFlags &= ~(FLAG_HAS_MODEL_WORLD | FLAG_HAS_VIEW_WORLD | FLAG_UNKNOWN20 | FLAG_HAS_WORLD_PLANES |
	              FLAG_HAS_WORLD_GUARD_PLANES);
	m_iFlags |= FLAG_NEEDS_WORLD_MODEL;
}

const TMatrix44& TRenderContext::GetModelWorldMatrix()
{
	if (!GetFlag(FLAG_HAS_MODEL_WORLD))
	{
		m_oModelWorld.Multiply(GetViewWorldMatrix(), m_oModelView);
		SetFlag(FLAG_HAS_MODEL_WORLD, true);
	}
	return m_oModelWorld;
}

const TMatrix44& TRenderContext::GetViewWorldMatrix()
{
	if (!GetFlag(FLAG_HAS_VIEW_WORLD))
	{
		m_oViewWorld.InvertOrthogonal(m_oWorldView);
		SetFlag(FLAG_HAS_VIEW_WORLD, true);
	}
	return m_oViewWorld;
}

const TMatrix44& TRenderContext::GetWorldModelMatrix()
{
	if (GetFlag(FLAG_NEEDS_WORLD_MODEL))
	{
		m_oWorldModel.Invert(GetModelWorldMatrix());
		SetFlag(FLAG_NEEDS_WORLD_MODEL, false);
	}
	return m_oWorldModel;
}

const TMatrix44& TRenderContext::GetViewModelMatrix()
{
	if (GetFlag(FLAG_NEEDS_VIEW_MODEL))
	{
		m_oViewModel.Invert(m_oModelView);
		SetFlag(FLAG_NEEDS_VIEW_MODEL, false);
	}
	return m_oViewModel;
}

const TPlane* TRenderContext::GetWorldPlanes()
{
	if (!GetFlag(FLAG_HAS_WORLD_PLANES))
	{
		TransformPlanes(m_aWorldPlanes, GetViewWorldMatrix(), m_aViewPlanes);
		SetFlag(FLAG_HAS_WORLD_PLANES, true);
	}
	return m_aWorldPlanes;
}

const TPlane* TRenderContext::GetWorldGuardPlanes()
{
	if (!GetFlag(FLAG_HAS_WORLD_GUARD_PLANES))
	{
		TransformPlanes(m_aWorldGuardPlanes, GetViewWorldMatrix(), m_aGuardPlanes);
		SetFlag(FLAG_HAS_WORLD_GUARD_PLANES, true);
	}
	return m_aWorldGuardPlanes;
}

int TRenderContext::CullSphereToFrustum(const TSphere* sphere, const TPlane* planes, int flags, int planeMask)
{
	const TVector4& centre = sphere->AsVector4(); // w is the radius
	int remaining = flags & planeMask;
	for (int bit = 1; remaining != 0; bit <<= 1, ++planes)
	{
		if ((remaining & bit) == 0)
			continue;
		const float distance = TVector4::DotProduct3(centre, planes->AsVector4()) - planes->d;
		if (centre.w < distance)
			return -1;
		if (distance < -centre.w)
			flags &= ~bit;
		remaining &= ~bit;
	}
	return flags;
}

int TRenderContext::CullAABoxToFrustum(const TAABox* box, const TPlane* planes, int flags, int planeMask)
{
	int remaining = flags & planeMask;
	for (int bit = 1; remaining != 0; bit <<= 1, ++planes)
	{
		if ((remaining & bit) == 0)
			continue;
		TVector3 normal;
		normal.Abs(planes->GetNormal());
		const float distance = TVector3::DotProduct(box->GetCentre(), planes->GetNormal()) - planes->d;
		const float extent = TVector3::DotProduct(box->GetBounds(), normal);
		if (extent < distance)
			return -1;
		if (distance < -extent)
			flags &= ~bit;
		remaining &= ~bit;
	}
	return flags;
}

bool TRenderContext::CullSphereToFrustumSimple(const TSphere& sphere, const TPlane* planes, int)
{
	const TVector4& centre = sphere.AsVector4();
	for (int i = 0; i < PLANE_COUNT; ++i)
	{
		if (centre.w < TVector4::DotProduct3(centre, planes[i].AsVector4()) - planes[i].d)
			return false;
	}
	return true;
}

bool TRenderContext::GetFlag(FLAG flag) const
{
	return (m_iFlags & flag) != 0;
}

void TRenderContext::SetFlag(FLAG flag, bool set)
{
	if (set)
		m_iFlags |= flag;
	else
		m_iFlags &= ~flag;
}

bool TRenderContext::IsDirty()
{
	return GetFlag(FLAG_DIRTY);
}

void TRenderContext::SetDirty(bool dirty)
{
	if (dirty)
	{
		m_iFlags &= ~(FLAG_UNKNOWN10 | FLAG_UNKNOWN20 | FLAG_HAS_WORLD_PLANES | FLAG_HAS_WORLD_GUARD_PLANES);
	}
	SetFlag(FLAG_DIRTY, dirty);
}

TRenderInterface& TRenderContext::GetRenderer() const
{
	return *m_pRenderer;
}

void TRenderContext::SetProjType(PROJTYPE type)
{
	m_eProjType = type;
	SetDirty(true);
}

TRenderContext::PROJTYPE TRenderContext::GetProjType() const
{
	return m_eProjType;
}

void TRenderContext::SetViewportParameters(const VIEWPORTPARAMS& params)
{
	m_oViewportParams = params;
	SetDirty(true);
}

const TRenderContext::VIEWPORTPARAMS& TRenderContext::GetViewportParameters() const
{
	return m_oViewportParams;
}

void TRenderContext::SetProjectionParameters(const PROJECTIONPARAMS& params)
{
	m_oProjParams = params;
	SetDirty(true);
}

const TRenderContext::PROJECTIONPARAMS& TRenderContext::GetProjectionParameters() const
{
	return m_oProjParams;
}

const TMatrix44& TRenderContext::GetModelViewMatrix() const
{
	return m_oModelView;
}

const TMatrix44& TRenderContext::GetWorldViewMatrix() const
{
	return m_oWorldView;
}

const TPlane* TRenderContext::GetViewPlanes() const
{
	return m_aViewPlanes;
}

const TPlane* TRenderContext::GetGuardPlanes() const
{
	return m_aGuardPlanes;
}

void TRenderContext::GetViewPlanes(TPlane* planes, int count) const
{
	std::copy_n(m_aViewPlanes, count, planes);
}

void TRenderContext::GetGuardPlanes(TPlane* planes, int count) const
{
	std::copy_n(m_aGuardPlanes, count, planes);
}

void TRenderContext::GetWorldPlanes(TPlane* planes, int count)
{
	std::copy_n(GetWorldPlanes(), count, planes);
}

void TRenderContext::GetWorldGuardPlanes(TPlane* planes, int count)
{
	std::copy_n(GetWorldGuardPlanes(), count, planes);
}

void TRenderContext::SetClipFlags(int flags)
{
	m_iClipFlags = flags;
}

int TRenderContext::GetClipFlags() const
{
	return m_iClipFlags;
}

int TRenderContext::GetGuardFlags() const
{
	return m_iGuardFlags;
}

void TRenderContext::EnableFog(bool enable)
{
	SetFlag(FLAG_FOG, enable);
}

bool TRenderContext::IsFogEnabled() const
{
	return GetFlag(FLAG_FOG);
}

void TRenderContext::SetFogDistance(float start, float end)
{
	m_fFogStart = start;
	m_fFogEnd = end;
	SetDirty(true);
}

void TRenderContext::GetFogDistance(float& start, float& end) const
{
	start = m_fFogStart;
	end = m_fFogEnd;
}

void TRenderContext::SetFogColour(const TVector4& colour)
{
	m_oFogColour = colour;
}

void TRenderContext::SetFogColour(float red, float green, float blue)
{
	m_oFogColour.Set(red, green, blue, 0.0f);
}

const TVector4& TRenderContext::GetFogColour() const
{
	return m_oFogColour;
}

void TRenderContext::GetFogColour(TVector4& colour) const
{
	colour = m_oFogColour;
}

void TRenderContext::SetAmbientColour(const TVector4& colour)
{
	m_oAmbientColour = colour;
}

void TRenderContext::SetAmbientColour(float red, float green, float blue)
{
	m_oAmbientColour.Set(red, green, blue, 0.0f);
}

const TVector4& TRenderContext::GetAmbientColour() const
{
	return m_oAmbientColour;
}

void TRenderContext::GetAmbientColour(TVector4& colour) const
{
	colour = m_oAmbientColour;
}

TSun& TRenderContext::GetSun()
{
	return m_oSun;
}

TAtmosphere& TRenderContext::GetAtmosphere()
{
	return m_oAtmosphere;
}

void TRenderContext::SetSkeletonInstance(TSkeletonInstance* skeleton)
{
	m_pSkeletonInstance = skeleton;
}

TSkeletonInstance* TRenderContext::GetSkeletonInstance()
{
	return m_pSkeletonInstance;
}

} // namespace Toshi
