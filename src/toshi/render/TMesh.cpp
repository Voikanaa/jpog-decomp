#include "toshi/render/TMesh.h"

#include "toshi/render/DefineClass.h"

namespace Toshi
{

JPOG_DEFINE_ABSTRACT_CLASS(TMesh, TResource)

TMesh::TMesh() : m_pMaterial(nullptr), m_pShader(nullptr)
{
}

TMesh::TMesh(const TMesh& other) = default;
TMesh::~TMesh() = default;

bool TMesh::Render()
{
	return true;
}

TMaterial* TMesh::GetMaterial()
{
	return m_pMaterial;
}

TShader* TMesh::GetShader()
{
	return m_pShader;
}

void TMesh::SetMaterial(TMaterial* material)
{
	m_pMaterial = material;
}

void TMesh::SetShader(TShader* shader)
{
	m_pShader = shader;
}

} // namespace Toshi
