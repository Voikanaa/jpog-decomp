#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/kernel/math/TPlane.h"
#include "toshi/kernel/math/TVector4.h"
#include "toshi/render/TAtmosphere.h"
#include "toshi/render/TSun.h"

namespace Toshi
{

class TAABox;
class TRenderInterface;
class TSkeletonInstance;
class TSphere;

// The state things are drawn with (TRenderInterface.dll): matrices, projection, frustum, fog and light.
// A matrix's name says where from and to: model-view turns model into view coordinates. The view and
// guard planes are filled in by Update(), which TRenderD3DInterface.dll implements.
class TRenderContext
{
public:
	enum PROJTYPE : int // our names, as in TCameraObject
	{
		PROJTYPE_PERSPECTIVE,
		PROJTYPE_ORTHOGRAPHIC,
	};

	struct VIEWPORTPARAMS
	{
		float fX;
		float fY;
		float fWidth;
		float fHeight;
		float fMinZ;
		float fMaxZ;
	};

	struct PROJECTIONPARAMS
	{
		float fCentreX;
		float fCentreY;
		float fProjX; // half the height / tan(half the vertical angle of view)
		float fProjY;
		float fNearClip;
		float fFarClip;
	};

	explicit TRenderContext(TRenderInterface& renderer);
	virtual ~TRenderContext();
	virtual void SetModelViewMatrix(const TMatrix44& matrix);
	virtual void SetWorldViewMatrix(const TMatrix44& matrix);
	virtual void Update() = 0;

	TRenderInterface& GetRenderer() const;

	void SetProjType(PROJTYPE type);
	PROJTYPE GetProjType() const;
	void SetViewportParameters(const VIEWPORTPARAMS& params);
	const VIEWPORTPARAMS& GetViewportParameters() const;
	void SetProjectionParameters(const PROJECTIONPARAMS& params);
	const PROJECTIONPARAMS& GetProjectionParameters() const;

	const TMatrix44& GetModelViewMatrix() const;
	const TMatrix44& GetWorldViewMatrix() const;
	// Computed when needed.
	const TMatrix44& GetModelWorldMatrix();
	const TMatrix44& GetViewWorldMatrix();
	const TMatrix44& GetWorldModelMatrix();
	const TMatrix44& GetViewModelMatrix();

	// The 6 planes of the frustum, facing outwards, in view or world coordinates; or copies of the first few.
	const TPlane* GetViewPlanes() const;
	void GetViewPlanes(TPlane* planes, int count) const;
	const TPlane* GetWorldPlanes();
	void GetWorldPlanes(TPlane* planes, int count);
	// The same of the larger area within which the hardware clips by itself.
	const TPlane* GetGuardPlanes() const;
	void GetGuardPlanes(TPlane* planes, int count) const;
	const TPlane* GetWorldGuardPlanes();
	void GetWorldGuardPlanes(TPlane* planes, int count);

	// One bit for each plane that things have to be clipped at.
	void SetClipFlags(int flags);
	int GetClipFlags() const;
	int GetGuardFlags() const;

	// Compare with the planes whose bits are set in both flags. Return -1 if it is outside of one, else
	// `flags` without the planes it is completely inside of.
	static int TSTDCALL CullSphereToFrustum(const TSphere* sphere, const TPlane* planes, int flags, int planeMask);
	static int TSTDCALL CullAABoxToFrustum(const TAABox* box, const TPlane* planes, int flags, int planeMask);
	// Whether it is at least partly inside of all 6 planes.
	static bool TSTDCALL CullSphereToFrustumSimple(const TSphere& sphere, const TPlane* planes, int unused);

	void EnableFog(bool enable);
	bool IsFogEnabled() const;
	void SetFogDistance(float start, float end);
	void GetFogDistance(float& start, float& end) const;
	void SetFogColour(const TVector4& colour);
	void SetFogColour(float red, float green, float blue);
	const TVector4& GetFogColour() const;
	void GetFogColour(TVector4& colour) const;
	void SetAmbientColour(const TVector4& colour);
	void SetAmbientColour(float red, float green, float blue);
	const TVector4& GetAmbientColour() const;
	void GetAmbientColour(TVector4& colour) const;

	TSun& GetSun();
	TAtmosphere& GetAtmosphere();

	// The skeleton of the model being drawn.
	void SetSkeletonInstance(TSkeletonInstance* skeleton);
	TSkeletonInstance* GetSkeletonInstance();

protected:
	// The names of the values are not exported, ours start with FLAG_.
	enum FLAG : int
	{
		FLAG_DIRTY = 0x1, // Update() has to run
		FLAG_FOG = 0x2,
		FLAG_HAS_MODEL_WORLD = 0x4,
		FLAG_HAS_VIEW_WORLD = 0x8,
		FLAG_UNKNOWN10 = 0x10,
		FLAG_UNKNOWN20 = 0x20,
		FLAG_HAS_WORLD_PLANES = 0x40,
		FLAG_HAS_WORLD_GUARD_PLANES = 0x80,
		FLAG_NEEDS_WORLD_MODEL = 0x100,
		FLAG_NEEDS_VIEW_MODEL = 0x200,
	};

	bool GetFlag(FLAG flag) const;
	void SetFlag(FLAG flag, bool set);
	bool IsDirty();
	void SetDirty(bool dirty);

private:
	TRenderInterface* m_pRenderer;
	int m_iFlags;
	int m_iClipFlags;
	int m_iGuardFlags;
	PROJTYPE m_eProjType;
	VIEWPORTPARAMS m_oViewportParams;
	PROJECTIONPARAMS m_oProjParams;
	TSkeletonInstance* m_pSkeletonInstance;
	TMatrix44 m_oModelView;
	TMatrix44 m_oWorldView;
	TMatrix44 m_oModelWorld;
	TMatrix44 m_oViewWorld;
	TVector4 m_oAmbientColour;
	TVector4 m_oFogColour;
	float m_fFogStart;
	float m_fFogEnd;

protected: // Update() computes them
	TPlane m_aViewPlanes[6];
	TPlane m_aWorldPlanes[6];
	TPlane m_aGuardPlanes[6];
	TPlane m_aWorldGuardPlanes[6];

private:
	TSun m_oSun;
	TAtmosphere m_oAtmosphere;
	TMatrix44 m_oWorldModel;
	TMatrix44 m_oViewModel;
};

JPOG_ASSERT_SIZE(TRenderContext, 0x484);

} // namespace Toshi
