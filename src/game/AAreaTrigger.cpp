#include "game/AAreaTrigger.h"

#include "game/ALensFlareParticles.h"
#include "game/ASaveData.h"
#include "game/Ground.h"
#include "game/UnitLink.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

#include <cmath>

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector2;
using Toshi::TVector3;

JPOG_DEFINE_CLASS_WITH_VERSION(AAreaTrigger, ATrigger, 0x30000)

const float AAreaTrigger::sm_cfLightHeight = 0.5f;
const float AAreaTrigger::sm_cfMetersPerLight = 8.0f;
const float AAreaTrigger::sm_cfLightSize = 1.0f;

namespace
{

constexpr int NUM_CORNERS = 4;
constexpr float VISIBLE_DISTANCE = 160.0f; // from the nearer end of an edge
constexpr float BRIGHTNESS = 0.5f;
constexpr float STEADY_BRIGHTNESS = 0.2f;

} // namespace

AAreaTrigger::AAreaTrigger() : m_apEdges(10, 0), m_vTargetPos(TVector2::VEC_ZERO)
{
}

AAreaTrigger::~AAreaTrigger()
{
	DestroyParticles();
}

bool AAreaTrigger::Serialise(ASaveData& data)
{
	ATrigger::Serialise(data);
	for (int corner = 0; corner < NUM_CORNERS; ++corner)
		data.PutValue("Point", m_oArea.GetPosition(corner));
	data.PutValue("Visible", IsVisible());
	data.PutValue("Target", m_vTargetPos);
	return true;
}

bool AAreaTrigger::Deserialise(ASaveData& data)
{
	ATrigger::Deserialise(data);
	TVector2 corners[NUM_CORNERS];
	for (TVector2& corner : corners)
		data.GetValue("Point", corner);
	m_oArea.CreateBoundingBox(corners);
	const int version = data.GetClassVersionMajor(m_sClass);
	if (version >= 2)
	{
		bool isVisible = false;
		data.GetValue("Visible", isVisible);
		SetVisible(isVisible);
	}
	if (version >= 3)
		data.GetValue("Target", m_vTargetPos);
	else
		SetTargetPosToCenterOfArea();
	return true;
}

bool AAreaTrigger::IsConditionMet(float)
{
	return false;
}

ACollider2D& AAreaTrigger::GetAreaTrigger()
{
	return m_oArea;
}

// Quirk `trigger-edges`: the original wants to show the new edges if the old ones were visible, but asks for that after
// it removed them.
void AAreaTrigger::SetTriggerArea(TVector2* corners, int)
{
	m_oArea.CreateBoundingBox(corners);
	DestroyParticles();
	if (m_vTargetPos.IsEqual(TVector2::VEC_ZERO))
		SetTargetPosToCenterOfArea();
}

const TVector2& AAreaTrigger::GetTriggerPosition(const int& corner)
{
	return m_oArea.GetPosition(corner);
}

bool AAreaTrigger::IsPositionInArea(const TVector2& position)
{
	return m_oArea.IsInsideBox(position, 0.0f, TVector2::VEC_ZERO);
}

void AAreaTrigger::SetVisible(bool isVisible)
{
	if (!isVisible)
	{
		DestroyParticles();
		return;
	}
	if (IsVisible())
		return;
	for (int edge = 0; edge < NUM_CORNERS; ++edge)
		m_apEdges.Push(jpog::CreateLensFlares());
	for (int edge = 0; edge < NUM_CORNERS; ++edge)
	{
		if (m_apEdges[edge] != nullptr)
			AddEdge(m_apEdges[edge], m_oArea.GetPosition(edge), m_oArea.GetPosition((edge + 1) % NUM_CORNERS));
	}
}

bool AAreaTrigger::IsVisible() const
{
	return m_apEdges.GetNumElements() > 0;
}

void AAreaTrigger::DestroyParticles()
{
	for (int edge = 0; edge < m_apEdges.GetNumElements(); ++edge)
	{
		if (m_apEdges[edge] != nullptr)
			jpog::StopParticles(m_apEdges[edge]);
	}
	m_apEdges.Clear();
}

void AAreaTrigger::AddEdge(ALensFlareParticles* particles, const TVector2& start, const TVector2& end)
{
	const TVector2 difference = end - start;
	const float length = difference.Magnitude();
	if (length < Toshi::TMath::FLOATEPSILON)
		return;
	const TVector2 middle = (start + end) / 2.0f;
	particles->SetPosition(TVector3(middle.x, -jpog::GetGroundHeight(middle.x, middle.y), middle.y));
	const int last = static_cast<int>(std::lrint(static_cast<double>(length / sm_cfMetersPerLight)));
	for (int i = 0; i <= last; ++i)
	{
		// The original divides by zero for an edge that is too short for two lights.
		const float share = last > 0 ? static_cast<float>(i) / static_cast<float>(last) : 0.0f;
		const TVector2 place = start + difference * share;
		const float ground = -jpog::GetGroundHeight(place.x, place.y);
		particles->AddLight(TVector3(place.x, -sm_cfLightHeight + ground, place.y), ALensFlareParticles::COLOUR_ORANGE);
	}
	particles->SetBrightness(BRIGHTNESS, STEADY_BRIGHTNESS);
	particles->SetSize(6.0f, 10.0f);
	const float distance = length / 2.0f + VISIBLE_DISTANCE;
	particles->SetFadeFactor(1.0f / (distance * distance));
}

void AAreaTrigger::SetTargetPosToCenterOfArea()
{
	m_vTargetPos = TVector2::VEC_ZERO;
	for (int corner = 0; corner < NUM_CORNERS; ++corner)
		m_vTargetPos.Add(m_oArea.GetPosition(corner));
	m_vTargetPos.Multiply(1.0f / NUM_CORNERS);
}

const TVector2& AAreaTrigger::GetTargetPos() const
{
	return m_vTargetPos;
}

void AAreaTrigger::SetTargetPos(const TVector2& position)
{
	m_vTargetPos = position;
}
