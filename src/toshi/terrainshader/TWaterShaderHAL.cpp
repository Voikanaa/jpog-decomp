#include "toshi/terrainshader/TWaterShaderHAL.h"

#include "toshi/render/DefineClass.h"
#include "toshi/renderd3d/ShaderHelpers.h"
#include "toshi/terrain/TTerrainInterface.h"
#include "toshi/terrainshader/TTerrainShaderHAL.h"

namespace Toshi
{

using namespace jpog;

namespace
{

struct ShaderBase
{
	static inline AbstractClass m_sClass{"TWaterShader", TShader::m_sClass};
};
struct MaterialBase
{
	static inline AbstractClass m_sClass{"TWaterMaterial", TMaterial::m_sClass};
};
struct MeshBase
{
	static inline AbstractClass m_sClass{"TWaterMesh", TMesh::m_sClass};
};

// See SetSunTheta.
UnusedSky& GetUnusedSky()
{
	static UnusedSky s_oSky;
	return s_oSky;
}

} // namespace

JPOG_DEFINE_CLASS(TWaterMaterialHAL, MaterialBase)
JPOG_DEFINE_CLASS(TWaterMeshHAL, MeshBase)
JPOG_DEFINE_CLASS(TWaterShaderHAL, ShaderBase)

// ---------------------------------------------------------------------------------------------
// TWaterMaterialHAL
// ---------------------------------------------------------------------------------------------

TWaterMaterialHAL::TWaterMaterialHAL() = default;
TWaterMaterialHAL::TWaterMaterialHAL(const TWaterMaterialHAL& other) = default;
TWaterMaterialHAL::~TWaterMaterialHAL() = default;

void TWaterMaterialHAL::PreRender()
{
}

void TWaterMaterialHAL::PostRender()
{
}

TWaterShaderHAL* TWaterMaterialHAL::GetShader()
{
	return static_cast<TWaterShaderHAL*>(TMaterial::GetShader());
}

// ---------------------------------------------------------------------------------------------
// TWaterMeshHAL
// ---------------------------------------------------------------------------------------------

TWaterMeshHAL::TWaterMeshHAL() = default;
TWaterMeshHAL::TWaterMeshHAL(const TWaterMeshHAL& other) = default;
TWaterMeshHAL::~TWaterMeshHAL() = default;

bool TWaterMeshHAL::Render()
{
	return true;
}

bool TWaterMeshHAL::ComputeHeightStream()
{
	return true;
}

bool TWaterMeshHAL::Allocate()
{
	return true;
}

void TWaterMeshHAL::Deallocate()
{
}

bool TWaterMeshHAL::Lock(TLockBuffer*)
{
	return false;
}

void TWaterMeshHAL::Unlock(unsigned int, unsigned int)
{
}

TVector4& TWaterMeshHAL::GetAverageWorldspaceCentre()
{
	return m_oAverageCentre;
}

TWaterMaterialHAL* TWaterMeshHAL::GetMaterial()
{
	return static_cast<TWaterMaterialHAL*>(TMesh::GetMaterial());
}

TWaterShaderHAL* TWaterMeshHAL::GetShader()
{
	return static_cast<TWaterShaderHAL*>(TMesh::GetShader());
}

// ---------------------------------------------------------------------------------------------
// TWaterShaderHAL
// ---------------------------------------------------------------------------------------------

TWaterShaderHAL::TWaterShaderHAL() = default;
TWaterShaderHAL::TWaterShaderHAL(const TWaterShaderHAL& other) = default;
TWaterShaderHAL::~TWaterShaderHAL() = default;

bool TWaterShaderHAL::Create(TTerrainInterface* terrain)
{
	return TWaterShader::Create(terrain);
}

void TWaterShaderHAL::OnDestroy()
{
	if (m_pUnknown34 != nullptr)
		m_pUnknown34->DestroyResource();
	m_pUnknown34 = nullptr;
	m_pTerrain = nullptr;
	TWaterShader::OnDestroy();
}

bool TWaterShaderHAL::Validate()
{
	return IsValid() || TWaterShader::Validate();
}

// The original never returns from here if the shader is valid: it waits for something that it doesn't do. The game
// never gets there.
void TWaterShaderHAL::Invalidate()
{
	if (IsValid())
		TWaterShader::Invalidate();
}

void TWaterShaderHAL::Flush()
{
	if (m_pTerrain != nullptr)
		static_cast<TTerrainShaderHAL*>(m_pTerrain->GetTerrainShader())->RenderWater();
}

void TWaterShaderHAL::Render(TRenderPacket*)
{
}

bool TWaterShaderHAL::Render()
{
	return true;
}

TWaterMaterial* TWaterShaderHAL::CreateMaterial(const char*)
{
	return nullptr;
}

TWaterMesh* TWaterShaderHAL::CreateMesh(const char* name)
{
	auto* mesh = static_cast<TWaterMeshHAL*>(GetRenderer()->CreateResource(&TWaterMeshHAL::m_sClass, name, this));
	mesh->SetShader(this);
	return mesh;
}

void TWaterShaderHAL::SetSunTheta(float theta)
{
	GetUnusedSky().oSun.SetTheta(theta);
}

void TWaterShaderHAL::SetSunIntensity(float intensity)
{
	GetUnusedSky().oSun.SetIntensity(intensity);
}

void TWaterShaderHAL::SetBetaRayMult(float mult)
{
	GetUnusedSky().oAtmosphere.SetAtmBetaRayMult(mult);
}

void TWaterShaderHAL::SetBetaMieMult(float mult)
{
	GetUnusedSky().oAtmosphere.SetAtmBetaMieMult(mult);
}

void TWaterShaderHAL::SetInscatteringMult(float mult)
{
	GetUnusedSky().oAtmosphere.SetAtmInscatteringMult(mult);
}

void TWaterShaderHAL::SetHG(float hg)
{
	GetUnusedSky().oAtmosphere.SetAtmHGg(hg);
}

void TWaterShaderHAL::SetReflectance(float reflectance)
{
	GetUnusedSky().fReflectance = reflectance;
}

float TWaterShaderHAL::GetSunTheta()
{
	return GetUnusedSky().oSun.GetTheta();
}

float TWaterShaderHAL::GetSunIntensity()
{
	return GetUnusedSky().oSun.GetIntensity();
}

float TWaterShaderHAL::GetBetaRayMult()
{
	return GetUnusedSky().oAtmosphere.GetAtmBetaRayMult();
}

float TWaterShaderHAL::GetBetaMieMult()
{
	return GetUnusedSky().oAtmosphere.GetAtmBetaMieMult();
}

float TWaterShaderHAL::GetInscatteringMult()
{
	return GetUnusedSky().oAtmosphere.GetAtmInscatteringMult();
}

float TWaterShaderHAL::GetHG()
{
	return GetUnusedSky().oAtmosphere.GetAtmHGg();
}

float TWaterShaderHAL::GetReflectance()
{
	return GetUnusedSky().fReflectance;
}

void TWaterShaderHAL::SetAmbient(TVector3&)
{
}

void TWaterShaderHAL::SetSun(TVector3&)
{
}

void TWaterShaderHAL::SetLightColours(TVector3&, TVector3&)
{
}

TRenderD3DInterface* TWaterShaderHAL::GetRenderer() const
{
	return static_cast<TRenderD3DInterface*>(TWaterShader::GetRenderer());
}

} // namespace Toshi
