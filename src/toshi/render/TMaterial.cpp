#include "toshi/render/TMaterial.h"

#include "toshi/render/DefineClass.h"

namespace Toshi
{

JPOG_DEFINE_ABSTRACT_CLASS(TMaterial, TResource)

TMaterial::TMaterial() : m_uiFlags(0), m_pShader(nullptr), m_pRegMaterial(nullptr), m_uiNumTextures(0)
{
}

TMaterial::TMaterial(const TMaterial& other) = default;
TMaterial::~TMaterial() = default;

void TMaterial::PreRender()
{
}

void TMaterial::PostRender()
{
}

unsigned int TMaterial::GetFlags()
{
	return m_uiFlags;
}

void TMaterial::SetFlags(unsigned int flags)
{
	m_uiFlags = flags;
}

void TMaterial::SetFlag(unsigned int flag, bool set)
{
	m_uiFlags = set ? m_uiFlags | flag : m_uiFlags & ~flag;
}

unsigned int TMaterial::GetNumTextures() const
{
	return m_uiNumTextures;
}

void TMaterial::SetNumTextures(unsigned int count)
{
	m_uiNumTextures = count;
}

TRegMaterial* TMaterial::GetRegMaterial()
{
	return m_pRegMaterial;
}

void TMaterial::SetRegMaterial(TRegMaterial* regMaterial)
{
	m_pRegMaterial = regMaterial;
}

TShader* TMaterial::GetShader()
{
	return m_pShader;
}

void TMaterial::SetShader(TShader* shader)
{
	m_pShader = shader;
}

} // namespace Toshi
