#include "game/APositionArrow.h"

#include "game/AAnimatableObject.h"
#include "game/AAnimatableObjectCreateData.h"
#include "game/AModel.h"
#include "game/Ground.h"
#include "game/UnitLink.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TGFXFileObject.h"

#include <cmath>

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector2;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(APositionArrow, TObject)

namespace
{

constexpr float SCALE = 3.5f;

} // namespace

APositionArrow::APositionArrow() : m_vPosition(TVector2::VEC_ZERO)
{
	AAnimatableObjectCreateData data;
	data.SetModelName(Toshi::TFile::ConcatPath(Toshi::TCString("Data/Models/"), Toshi::TCString("arrow")));
	m_pModel = new AAnimatableObject();
	m_pModel->Create(data, jpog::GetSceneLights(jpog::LIGHTS_VALID));
	m_pModel->SetRender(false, false);
	m_pModel->SetScaleDirect(SCALE);
}

APositionArrow::~APositionArrow()
{
	m_pModel->SetRender(false, false);
	delete m_pModel;
}

void APositionArrow::Update(const float& deltaTime)
{
	const TVector3 position = m_vPosition.GetVector3XZ();
	const float sine = static_cast<float>(std::sin(static_cast<double>(m_fPhase)));
	m_fHeight = sine * m_fWaveAmplitude + m_fHeightOffset;
	m_fPhase = deltaTime * m_fWaveFreq + m_fPhase;
	Toshi::TMath::NormaliseAngle(m_fPhase);
	const float ground = -jpog::GetGroundHeight(position.x, position.z);
	m_pModel->SetTranslateDirect(TVector3(position.x, -m_fHeight + ground, position.z));
}

void APositionArrow::Render()
{
	m_pModel->SetScaleDirect(SCALE);
}

bool APositionArrow::IsVisible()
{
	const AModelInstanceData* model = m_pModel->GetModelInstance();
	return model && (model->m_uiFlags & AModelInstanceData::FLAG_VISIBLE) != 0;
}

void APositionArrow::SetVisible(const bool& isVisible)
{
	m_pModel->SetVisible(isVisible);
	m_pModel->SetRender(isVisible, false);
}

const TVector2& APositionArrow::GetPosition()
{
	return m_vPosition;
}

void APositionArrow::SetPosition(const TVector2& position)
{
	m_vPosition = position;
}

void APositionArrow::SetPosition(const TVector3& position)
{
	m_vPosition.SetXZFromVector3(position);
}

void APositionArrow::SetTerrainHeightOffset(const float& offset)
{
	m_fHeightOffset = offset;
}

void APositionArrow::SetWaveAmplitude(const float& amplitude)
{
	m_fWaveAmplitude = amplitude;
}

void APositionArrow::SetWaveFreq(const float& frequency)
{
	m_fWaveFreq = frequency;
}

void APositionArrow::SetSceneGraphGroup(const AGameController::SCENEGRAPHMODELGROUPS& group)
{
	Toshi::TLightingNode* lights = jpog::GetSceneLights(static_cast<jpog::SceneLights>(group));
	m_pModel->GetModelInstance()->GetSequence()->GetTransformObject()->SetParent(lights);
}
