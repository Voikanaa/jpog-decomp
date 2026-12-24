#include "toshi/lineshader/TLineShader.h"

#include "toshi/kernel/math/TVector3.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TRenderInterface.h"

#include <cstdint>

namespace Toshi
{

namespace
{

struct LineVertex
{
	float afPosition[3];
	std::uint32_t uiColour;
};
static_assert(sizeof(LineVertex) == 16);

} // namespace

JPOG_DEFINE_ABSTRACT_CLASS(TLineMaterial, TMaterial)
JPOG_DEFINE_ABSTRACT_CLASS(TLineMesh, TMesh)
JPOG_DEFINE_ABSTRACT_CLASS(TLineShader, TShader)
JPOG_DEFINE_CLASS(TLineMaterialHAL, TLineMaterial)
JPOG_DEFINE_CLASS(TLineMeshHAL, TLineMesh)
JPOG_DEFINE_CLASS(TLineShaderHAL, TLineShader)

TLineMaterial::TLineMaterial() = default;
TLineMaterial::TLineMaterial(const TLineMaterial& other) = default;
TLineMaterial::~TLineMaterial() = default;

TLineShader* TLineMaterial::GetShader()
{
	return static_cast<TLineShader*>(TMaterial::GetShader());
}

void TLineMaterial::SetShader(TLineShader* shader)
{
	TMaterial::SetShader(shader);
}

TLineMesh::TLineMesh() = default;
TLineMesh::TLineMesh(const TLineMesh& other) = default;
TLineMesh::~TLineMesh() = default;

TLineMaterial* TLineMesh::GetMaterial()
{
	return static_cast<TLineMaterial*>(TMesh::GetMaterial());
}

void TLineMesh::SetMaterial(TLineMaterial* material)
{
	TMesh::SetMaterial(material);
}

TLineShader* TLineMesh::GetShader()
{
	return static_cast<TLineShader*>(TMesh::GetShader());
}

void TLineMesh::SetShader(TLineShader* shader)
{
	TMesh::SetShader(shader);
}

bool TLineMesh::Render()
{
	return true;
}

TLineShader::TLineShader() = default;
TLineShader::TLineShader(const TLineShader& other) = default;
TLineShader::~TLineShader() = default;

bool TLineShader::Create()
{
	return TShader::Create();
}

TLineMaterialHAL::TLineMaterialHAL() = default;
TLineMaterialHAL::TLineMaterialHAL(const TLineMaterialHAL& other) = default;
TLineMaterialHAL::~TLineMaterialHAL() = default;

TLineShaderHAL* TLineMaterialHAL::GetShader()
{
	return static_cast<TLineShaderHAL*>(TLineMaterial::GetShader());
}

TLineMeshHAL::TLineMeshHAL() = default;
TLineMeshHAL::TLineMeshHAL(const TLineMeshHAL& other) = default;
TLineMeshHAL::~TLineMeshHAL() = default;

TLineMaterialHAL* TLineMeshHAL::GetMaterial()
{
	return static_cast<TLineMaterialHAL*>(TLineMesh::GetMaterial());
}

TLineShaderHAL::TLineShaderHAL() = default;
TLineShaderHAL::TLineShaderHAL(const TLineShaderHAL& other) = default;
TLineShaderHAL::~TLineShaderHAL() = default;

bool TLineShaderHAL::Create()
{
	return TLineShader::Create();
}

bool TLineShaderHAL::Validate()
{
	return true;
}

void TLineShaderHAL::Invalidate()
{
}

void TLineShaderHAL::OnDestroy()
{
	TLineShader::OnDestroy();
}

void TLineShaderHAL::Render(TRenderPacket*)
{
}

TLineMaterial* TLineShaderHAL::CreateMaterial(const char*)
{
	return nullptr;
}

TLineMesh* TLineShaderHAL::CreateMesh(const char*)
{
	return nullptr;
}

void TLineShaderHAL::RenderLine(TVector3& from, TVector3& to, unsigned int fromColour, unsigned int toColour)
{
	const std::uint16_t indices[] = {0, 1};
	const LineVertex vertices[] = {{{from.x, from.y, from.z}, fromColour}, {{to.x, to.y, to.z}, toColour}};
	TShader::GetRenderer()->RenderIndexPrimitive(TRenderInterface::PRIMITIVETYPE_LINES, 2, 1, indices, vertices,
	                                             sizeof(LineVertex));
}

TRenderD3DInterface* TLineShaderHAL::GetRenderer() const
{
	// A static_cast would need the header of the Direct3D renderer, which only builds on Windows.
	return reinterpret_cast<TRenderD3DInterface*>(TShader::GetRenderer());
}

} // namespace Toshi
