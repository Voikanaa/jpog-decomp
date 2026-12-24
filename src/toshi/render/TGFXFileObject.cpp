#include "toshi/render/TGFXFileObject.h"

#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TModel.h"
#include "toshi/render/TRenderContext.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TScene.h"

#include <cstring>

namespace Toshi
{

JPOG_DEFINE_CLASS(TGFXFileObject, TSceneObject)
JPOG_DEFINE_CLASS(TGFXFileInstanceObject, TSceneObject)

// --- TGFXFileObject ---

TGFXFileObject::TGFXFileObject() : m_pModel(nullptr)
{
}

TGFXFileObject::~TGFXFileObject() = default;

bool TGFXFileObject::Create(char* path)
{
	m_pModel = TRenderInterface::GetRenderer()->CreateModel(path, true);
	return m_pModel != nullptr && TResource::Create();
}

void TGFXFileObject::OnDestroy()
{
	if (m_pModel == nullptr)
		return;
	m_pModel->Delete();
	m_pModel = nullptr;
	TResource::OnDestroy();
}

bool TGFXFileObject::Update(TScene& scene)
{
	return TSceneObject::Update(scene);
}

bool TGFXFileObject::Render(TScene& scene)
{
	return TSceneObject::Render(scene);
}

TGFXFileInstanceObject* TGFXFileObject::CreateInstance(const char* name, TResource* parent)
{
	if (parent == nullptr)
		parent = this;
	auto* instance = static_cast<TGFXFileInstanceObject*>(
	    GetRenderer()->CreateResource(&TGFXFileInstanceObject::m_sClass, name, parent));
	instance->Create(this);
	return instance;
}

TModel* TGFXFileObject::GetModel()
{
	return m_pModel;
}

// --- TGFXFileInstanceObject ---

bool TGFXFileInstanceObject::sm_bForceLowLOD = false;

TGFXFileInstanceObject::TGFXFileInstanceObject()
    : m_pFile(nullptr), m_pModelInstance(nullptr), m_pTransform(nullptr),
      m_uiModelFlags(FLAG_VISIBLE_MODEL | FLAG_DISTANCE_FADE), m_aTextureStages{0, -1, -1, -1},
      m_aTextureAlphas{128, 0, 0, 0}, m_fFadeStart(0.0f), m_fFadeEnd(0.0f)
{
}

TGFXFileInstanceObject::~TGFXFileInstanceObject() = default;

bool TGFXFileInstanceObject::Create(TGFXFileObject* file)
{
	if (IsCreated())
		return true;
	m_pFile = file;
	m_pTransform =
	    static_cast<TTransformObject*>(GetRenderer()->CreateResource(&TTransformObject::m_sClass, nullptr, Parent()));
	m_pTransform->Create();
	SetParent(m_pTransform);
	m_pModelInstance = m_pFile->GetModel()->CreateInstance();
	SetTextureStages(0, -1, -1, -1);
	SetTextureAlphas(128, 0, 0, 0);
	SetFade(0.0f, 0.0f);
	return TResource::Create();
}

void TGFXFileInstanceObject::DestroyResource()
{
	m_pTransform->DestroyResource();
	TResource::DestroyResource();
}

void TGFXFileInstanceObject::OnDestroy()
{
	if (m_pModelInstance != nullptr)
	{
		m_pModelInstance->Delete();
		m_pModelInstance = nullptr;
	}
}

bool TGFXFileInstanceObject::Update(TScene& scene)
{
	m_pModelInstance->Update(scene.GetDeltaTime());
	return true;
}

bool TGFXFileInstanceObject::Render(TScene& scene)
{
	TRenderInterface* renderer = TRenderInterface::GetRenderer();
	TRenderContext* context = renderer->GetCurrentRenderContext();
	auto* shader = static_cast<TSkinShader*>(renderer->GetSystemResource(TRenderInterface::SYSRESOURCE_SHSKIN));
	TModel* model = m_pModelInstance->GetModel();
	const TSphere sphere(m_pTransform->GetTranslate(), model->GetCoarseBoundingRadius());
	const int clipFlags = context->GetClipFlags();
	if ((m_uiModelFlags & FLAG_VISIBLE_MODEL) == 0)
		return false;
	if (model->GetCoarseBoundingRadius() > 0.0f &&
	    !TRenderContext::CullSphereToFrustumSimple(sphere, context->GetWorldPlanes(), 6))
		return false;

	TCameraObject* camera = scene.GetCurrentCamera();
	TVector3 offset;
	offset.Subtract(m_pTransform->GetTranslate(), camera->GetTransformObject()->GetTranslate());
	const float distance = offset.Magnitude();
	if (m_fFadeStart == m_fFadeEnd)
		SetFade(camera->GetNear(), camera->GetFar());

	const int numLODs = model->GetLODCount();
	const float lodDistance = m_fFadeEnd > distance ? distance : m_fFadeEnd;
	int lod = TMath::TruncToInt((lodDistance - camera->GetNear()) * static_cast<float>(numLODs) /
	                            (m_fFadeEnd - camera->GetNear()));
	if (lod >= numLODs)
		lod = numLODs - 1;
	if (lod < 0) // not checked in the original
		lod = 0;
	m_pModelInstance->SetLOD(lod);

	float alpha = 1.0f;
	if (GetDistanceAlphaFadeState() && m_fFadeStart <= distance && m_fFadeEnd > m_fFadeStart)
	{
		if (m_fFadeEnd < distance)
			return false;
		alpha = (m_fFadeEnd - distance) / (m_fFadeEnd - m_fFadeStart);
	}

	const float oldAlpha = shader->m_fAlpha;
	shader->m_fAlpha = alpha;
	const unsigned int stages =
	    shader->SetTextureStages(m_aTextureStages[0], m_aTextureStages[1], m_aTextureStages[2], m_aTextureStages[3]);
	const unsigned int alphas =
	    shader->SetTextureAlphas(m_aTextureAlphas[0], m_aTextureAlphas[1], m_aTextureAlphas[2], m_aTextureAlphas[3]);
	m_pTransform->Push(scene);
	context->SetClipFlags(clipFlags);
	m_pModelInstance->Render();
	context->SetClipFlags(clipFlags);
	m_pTransform->Pop(scene);
	shader->m_fAlpha = oldAlpha;
	shader->m_uiTextureStages = stages;
	shader->SetTextureAlphasDirect(alphas);
	return true;
}

TGFXFileObject* TGFXFileInstanceObject::GetGFXFile()
{
	return m_pFile;
}

TModelInstance* TGFXFileInstanceObject::GetModelInstance()
{
	return m_pModelInstance;
}

TTransformObject* TGFXFileInstanceObject::GetTransformObject()
{
	return m_pTransform;
}

bool TGFXFileInstanceObject::IsVisibile()
{
	return (m_uiModelFlags & FLAG_VISIBLE_MODEL) != 0;
}

bool TGFXFileInstanceObject::SetVisible(bool visible)
{
	const bool old = IsVisibile();
	m_uiModelFlags = (m_uiModelFlags & ~static_cast<unsigned int>(FLAG_VISIBLE_MODEL)) |
	                 (visible ? static_cast<unsigned int>(FLAG_VISIBLE_MODEL) : 0);
	return old;
}

void TGFXFileInstanceObject::SetFade(float start, float end)
{
	m_fFadeStart = start;
	m_fFadeEnd = end;
}

bool TGFXFileInstanceObject::GetDistanceAlphaFadeState()
{
	return (m_uiModelFlags & FLAG_DISTANCE_FADE) != 0;
}

bool TGFXFileInstanceObject::EnableDistanceAlphaFade(bool enable)
{
	const bool old = GetDistanceAlphaFadeState();
	m_uiModelFlags = (m_uiModelFlags & ~static_cast<unsigned int>(FLAG_DISTANCE_FADE)) |
	                 (enable ? static_cast<unsigned int>(FLAG_DISTANCE_FADE) : 0);
	return old;
}

void TGFXFileInstanceObject::SetTextureStages(signed char stage0, signed char stage1, signed char stage2,
                                              signed char stage3)
{
	m_aTextureStages[0] = stage0;
	m_aTextureStages[1] = stage1;
	m_aTextureStages[2] = stage2;
	m_aTextureStages[3] = stage3;
}

void TGFXFileInstanceObject::SetTextureStagesA(signed char* stages)
{
	std::memcpy(m_aTextureStages, stages, sizeof(m_aTextureStages));
}

void TGFXFileInstanceObject::GetTextureStages(signed char* stages)
{
	std::memcpy(stages, m_aTextureStages, sizeof(m_aTextureStages));
}

void TGFXFileInstanceObject::SetTextureAlphas(unsigned char alpha0, unsigned char alpha1, unsigned char alpha2,
                                              unsigned char alpha3)
{
	m_aTextureAlphas[0] = alpha0;
	m_aTextureAlphas[1] = alpha1;
	m_aTextureAlphas[2] = alpha2;
	m_aTextureAlphas[3] = alpha3;
}

void TGFXFileInstanceObject::SetTextureAlphasA(unsigned char* alphas)
{
	std::memcpy(m_aTextureAlphas, alphas, sizeof(m_aTextureAlphas));
}

void TGFXFileInstanceObject::GetTextureAlphas(unsigned char* alphas)
{
	std::memcpy(alphas, m_aTextureAlphas, sizeof(m_aTextureAlphas));
}

void TGFXFileInstanceObject::ForceLowLOD(bool force)
{
	sm_bForceLowLOD = force;
}

} // namespace Toshi
