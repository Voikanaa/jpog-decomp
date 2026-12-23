#include "toshi/render/TSceneObject.h"

#include "toshi/render/DefineClass.h"
#include "toshi/render/SceneChildren.h"
#include "toshi/render/TMesh.h"
#include "toshi/render/TRenderContext.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TScene.h"

namespace Toshi
{

JPOG_DEFINE_CLASS(TSceneObject, TResource)
JPOG_DEFINE_CLASS(TNullSceneResource, TSceneObject)
JPOG_DEFINE_CLASS(TTransformObject, TSceneObject)
JPOG_DEFINE_CLASS(TLightingNode, TSceneObject)
JPOG_DEFINE_CLASS(TSceneSysMesh, TSceneObject)
JPOG_DEFINE_CLASS(TTerrainObject, TSceneObject)
JPOG_DEFINE_CLASS(TJPShadowFudgeNode, TSceneObject)

// ---------------------------------------------------------------------------------------------
// TSceneObject, TNullSceneResource
// ---------------------------------------------------------------------------------------------

TSceneObject::TSceneObject() : m_uiFlags(FLAG_VISIBLE)
{
	MarkAsSceneObject();
}

TSceneObject::~TSceneObject() = default;

bool TSceneObject::Update(TScene& scene)
{
	ForEachSceneChild(*this, [&](TSceneObject& child) { child.Update(scene); });
	return true;
}

bool TSceneObject::Render(TScene& scene)
{
	if ((m_uiFlags & FLAG_VISIBLE) == 0)
		return true;
	ForEachSceneChild(*this,
	                  [&](TSceneObject& child)
	                  {
		                  if ((child.m_uiFlags & FLAG_VISIBLE) != 0)
			                  child.Render(scene);
	                  });
	return true;
}

bool TSceneObject::Recurse(TScene& scene)
{
	scene.m_uiOtherResources += ForEachSceneChild(*this, [&](TSceneObject& child) { child.Recurse(scene); });
	return true;
}

void TSceneObject::GetLocalMatrix(TMatrix44& matrix)
{
	matrix.Identity();
}

void TSceneObject::GetWorldMatrix(TMatrix44& matrix)
{
	matrix.Identity();
}

unsigned int TSceneObject::GetFlags()
{
	return m_uiFlags;
}

unsigned int TSceneObject::SetFlags(unsigned int flags)
{
	m_uiFlags = flags;
	return flags;
}

TNullSceneResource::TNullSceneResource() = default;
TNullSceneResource::~TNullSceneResource() = default;

// ---------------------------------------------------------------------------------------------
// TTransformObject
// ---------------------------------------------------------------------------------------------

namespace
{

void RotateEuler(TMatrix44& matrix, const TTransformData& data)
{
	const TVector3& angles = data.m_uRotation.oEuler;
	for (const unsigned char axis : data.m_aEulerOrder)
	{
		if (axis == TTransformData::EROT_X)
			matrix.RotateX(angles.x);
		else if (axis == TTransformData::EROT_Y)
			matrix.RotateY(angles.y);
		else if (axis == TTransformData::EROT_Z)
			matrix.RotateZ(angles.z);
	}
}

} // namespace

TTransformObject::TTransformObject()
{
	SetEulerOrder(TTransformData::EROT_Z, TTransformData::EROT_Y, TTransformData::EROT_X);
	SetMode(TTransformData::MODE_QUATERNION);
	SetQuat(TQuaternion::IDENTITY);
	SetTranslate(TVector3::VEC_ZERO);
	SetScale(1.0f);
}

TTransformObject::TTransformObject(const TTransformObject& other) : TSceneObject(), m_oData(other.m_oData)
{
}

TTransformObject& TTransformObject::operator=(const TTransformObject& other)
{
	if (&other != this)
		m_oData = other.m_oData;
	return *this;
}

TTransformObject::~TTransformObject() = default;

void TTransformObject::Push(TScene& scene)
{
	TStack<TMatrix44, 20>& stack = scene.GetRenderMatrixStack();
	const TVector3& scale = m_oData.m_oScale;
	TMatrix44 matrix;
	if (m_oData.m_eMode == TTransformData::MODE_QUATERNION)
	{
		matrix.PushQuaternion(m_oData.m_uRotation.oQuat, stack.Top(), m_oData.m_oTranslate);
		matrix.Scale(scale.x, scale.y, scale.z);
	}
	else if (m_oData.m_eMode == TTransformData::MODE_EULER)
	{
		matrix = stack.Top();
		matrix.Translate(m_oData.m_oTranslate);
		RotateEuler(matrix, m_oData);
		matrix.Scale(scale.x, scale.y, scale.z);
	}
	else
		matrix.Multiply(stack.Top(), m_oData.m_uRotation.oMatrix);
	stack.Push(matrix);
	GetRenderer()->GetCurrentRenderContext()->SetModelViewMatrix(matrix);
}

void TTransformObject::Pop(TScene& scene)
{
	TStack<TMatrix44, 20>& stack = scene.GetRenderMatrixStack();
	stack.Pop();
	GetRenderer()->GetCurrentRenderContext()->SetModelViewMatrix(stack.Top());
}

void TTransformObject::GetLocalMatrix(TMatrix44& matrix)
{
	if (m_oData.m_eMode == TTransformData::MODE_QUATERNION)
		matrix.SetFromQuaternion(m_oData.m_uRotation.oQuat);
	else if (m_oData.m_eMode == TTransformData::MODE_EULER)
		matrix.Identity();
	else
	{
		matrix = m_oData.m_uRotation.oMatrix;
		return;
	}
	matrix.SetTranslate(m_oData.m_oTranslate);
	if (m_oData.m_eMode == TTransformData::MODE_EULER)
		RotateEuler(matrix, m_oData);
	matrix.Scale(m_oData.m_oScale.x, m_oData.m_oScale.y, m_oData.m_oScale.z);
}

bool TTransformObject::RenderOld(TScene& scene)
{
	Push(scene);
	const bool result = TSceneObject::Render(scene);
	Pop(scene);
	return result;
}

TTransformData::MODE TTransformObject::GetMode()
{
	return m_oData.m_eMode;
}

TTransformData::MODE TTransformObject::SetMode(TTransformData::MODE mode)
{
	const TTransformData::MODE old = m_oData.m_eMode;
	m_oData.m_eMode = mode;
	return old;
}

const TQuaternion& TTransformObject::GetQuat()
{
	return m_oData.m_uRotation.oQuat;
}

const TVector3& TTransformObject::GetEuler()
{
	return m_oData.m_uRotation.oEuler;
}

const TMatrix44& TTransformObject::GetMatrix()
{
	return m_oData.m_uRotation.oMatrix;
}

const TVector3& TTransformObject::GetTranslate()
{
	if (m_oData.m_eMode == TTransformData::MODE_MATRIX)
		return m_oData.m_uRotation.oMatrix.AsBasisVector3(3);
	return m_oData.m_oTranslate;
}

const TVector3& TTransformObject::GetScale()
{
	return m_oData.m_oScale;
}

void TTransformObject::SetQuat(const TQuaternion& quat)
{
	m_oData.m_eMode = TTransformData::MODE_QUATERNION;
	m_oData.m_uRotation.oQuat = quat;
}

void TTransformObject::SetEuler(const TVector3& angles)
{
	m_oData.m_eMode = TTransformData::MODE_EULER;
	m_oData.m_uRotation.oEuler = angles;
}

void TTransformObject::SetMatrix(const TMatrix44& matrix)
{
	m_oData.m_eMode = TTransformData::MODE_MATRIX;
	m_oData.m_uRotation.oMatrix = matrix;
	matrix.GetTranslate(m_oData.m_oTranslate);
}

void TTransformObject::SetEulerOrder(TTransformData::EROT first, TTransformData::EROT second,
                                     TTransformData::EROT third)
{
	m_oData.m_aEulerOrder[0] = static_cast<unsigned char>(first);
	m_oData.m_aEulerOrder[1] = static_cast<unsigned char>(second);
	m_oData.m_aEulerOrder[2] = static_cast<unsigned char>(third);
}

void TTransformObject::SetTranslate(const TVector3& translate)
{
	m_oData.m_oTranslate = translate;
	if (m_oData.m_eMode == TTransformData::MODE_MATRIX)
		m_oData.m_uRotation.oMatrix.SetTranslate(translate);
}

void TTransformObject::SetScale(const TVector3& scale)
{
	m_oData.m_oScale = scale;
}

void TTransformObject::SetScale(float x, float y, float z)
{
	m_oData.m_oScale = TVector3(x, y, z);
}

void TTransformObject::SetScale(float scale)
{
	m_oData.m_oScale = TVector3(scale, scale, scale);
}

// ---------------------------------------------------------------------------------------------
// TLightingNode
// ---------------------------------------------------------------------------------------------

TLightingNode::TLightingNode() : m_oAmbientColour(0.0f, 0.0f, 0.0f, 1.0f)
{
}

TLightingNode::~TLightingNode() = default;

bool TLightingNode::Render(TScene& scene)
{
	if ((GetFlags() & FLAG_VISIBLE) == 0)
		return true;
	TRenderInterface* renderer = GetRenderer();
	TRenderContext* context = renderer->GetCurrentRenderContext();
	const TMatrix44 oldDirection = renderer->GetLightDirectionMatrix();
	const TMatrix44 oldColour = renderer->GetLightColourMatrix();
	const TVector4 oldAmbient = context->GetAmbientColour();
	renderer->SetLightDirectionMatrix(m_oLightDirection);
	renderer->SetLightColourMatrix(m_oLightColour);
	context->SetAmbientColour(m_oAmbientColour);
	const bool result = TSceneObject::Render(scene);
	renderer->SetLightDirectionMatrix(oldDirection);
	renderer->SetLightColourMatrix(oldColour);
	context->SetAmbientColour(oldAmbient);
	return result;
}

const TMatrix44& TLightingNode::GetLightDirectionMatrix() const
{
	return m_oLightDirection;
}

void TLightingNode::SetLightDirectionMatrix(const TMatrix44& matrix)
{
	m_oLightDirection = matrix;
}

const TMatrix44& TLightingNode::GetLightColourMatrix() const
{
	return m_oLightColour;
}

void TLightingNode::SetLightColourMatrix(const TMatrix44& matrix)
{
	m_oLightColour = matrix;
}

const TVector4& TLightingNode::GetAmbientColour() const
{
	return m_oAmbientColour;
}

void TLightingNode::SetAmbientColour(const TVector4& colour)
{
	m_oAmbientColour = colour;
}

void TLightingNode::SetAmbientColour(float red, float green, float blue)
{
	m_oAmbientColour.Set(red, green, blue, 0.0f);
}

// ---------------------------------------------------------------------------------------------
// TSceneSysMesh, TTerrainObject, TJPShadowFudgeNode
// ---------------------------------------------------------------------------------------------

TSceneSysMesh::TSceneSysMesh() : m_pMesh(nullptr)
{
	SetFlags(GetFlags() & ~1u);
}

TSceneSysMesh::~TSceneSysMesh() = default;

bool TSceneSysMesh::Render(TScene& scene)
{
	if (m_pMesh != nullptr)
	{
		TResource* parent = Parent();
		auto* transform = parent != nullptr && parent->IsA(TTransformObject::m_sClass)
		                      ? static_cast<TTransformObject*>(parent)
		                      : nullptr;
		if (transform != nullptr)
			transform->Push(scene);
		m_pMesh->Render();
		if (transform != nullptr)
			transform->Pop(scene);
	}
	return TSceneObject::Render(scene);
}

bool TSceneSysMesh::Create(TMesh* mesh)
{
	SetMesh(mesh);
	return TResource::Create();
}

TMesh* TSceneSysMesh::GetMesh()
{
	return m_pMesh;
}

bool TSceneSysMesh::SetMesh(TMesh* mesh)
{
	m_pMesh = mesh;
	return true;
}

TTerrainObject::TTerrainObject() : m_pTerrain(nullptr)
{
}

TTerrainObject::~TTerrainObject() = default;

// The original also computes the camera's frustum here, but uses it for nothing.
bool TTerrainObject::Render(TScene& scene)
{
	return TSceneObject::Render(scene);
}

bool TTerrainObject::Create(TTerrainInterface* terrain)
{
	SetTerrain(terrain);
	return TResource::Create();
}

TTerrainInterface* TTerrainObject::GetTerrain()
{
	return m_pTerrain;
}

bool TTerrainObject::SetTerrain(TTerrainInterface* terrain)
{
	m_pTerrain = terrain;
	return true;
}

TJPShadowFudgeNode::TJPShadowFudgeNode() = default;
TJPShadowFudgeNode::~TJPShadowFudgeNode() = default;

bool TJPShadowFudgeNode::Render(TScene& scene)
{
	return TSceneObject::Render(scene);
}

} // namespace Toshi
