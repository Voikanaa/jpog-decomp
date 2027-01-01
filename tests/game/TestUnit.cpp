#include "game/TestUnit.h"

#include "game/ACamera.h"
#include "game/AStationarySteer.h"
#include "game/TestParkState.h"
#include "game/UnitLink.h"
#include "pguicore/PGUIMenuTreeItemStyle.h"
#include "toshi/gui/TGUIColour.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/gui/TGUIStyle.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS(TestUnit, AUnit)

TestUnit::TestUnit(AUIDMap& map, unsigned int id)
{
	SetUID(id);
	map.Store(*this, m_pProxy);
}

TestUnit::~TestUnit()
{
	if (m_pProxy)
		m_pProxy->SetUnit(nullptr);
}

bool TestUnit::OnCreate()
{
	AUnit::OnCreate();
	SwitchToSteering(new AStationarySteer());
	return m_pSteer->Create(Toshi::TVector3(0.0f, 0.0f, 0.0f), *this, 0);
}

AAnimationSystem* jpog::GetAnimationSystem()
{
	return test::g_pAnimationSystem;
}

Toshi::TResource* jpog::GetSceneNode()
{
	return nullptr;
}

Toshi::TResource* jpog::GetSceneNode(bool, int)
{
	return nullptr;
}

Toshi::TResource* jpog::GetFlockSceneNode()
{
	return nullptr;
}

Toshi::TResource* jpog::GetAttachmentSceneNode()
{
	return nullptr;
}

Toshi::TVector3 jpog::GetCameraPosition()
{
	return jpog::test::g_oCameraPosition;
}

float jpog::GetWaterHeight()
{
	return 0.0f;
}

Toshi::TGUIScreen* jpog::GetGUIScreen()
{
	return test::g_pGuiScreen;
}

Toshi::TGUITextureSection* jpog::FindTextureSection(const Toshi::TPCString& name)
{
	return test::g_pGuiInterface ? test::g_pGuiInterface->FindTextureSection(name) : nullptr;
}

// Its items have a text and a picture.
PGUIMenuTreeItemStyle* jpog::GetOrderMenuStyle()
{
	static PGUIMenuTreeItemStyle* s_pStyle = nullptr;
	if (!s_pStyle)
	{
		auto* items = new Toshi::TGUIStyle;
		items->SetParameterCount(2);
		s_pStyle = new PGUIMenuTreeItemStyle(items, items, items, nullptr, nullptr, nullptr);
	}
	return s_pStyle;
}

bool jpog::AreUnitIconsShown()
{
	return test::g_bUnitIconsShown;
}

void jpog::ConvertToScreenCoords(Toshi::TVector3& position)
{
	position = position * 10.0f;
}

// The screen shows 45 degrees to all sides.
bool jpog::ConvertToScreenCoords(const ACamera& camera, const Toshi::TVector3& position, Toshi::TVector2& screen)
{
	Toshi::TQuaternion back = camera.GetOrientation();
	back.SetConjugate();
	Toshi::TVector3 place;
	Toshi::TQuaternion::RotateVector(place, back, position - camera.GetPosition());
	const Toshi::TVector2 half = GetRenderScreenSize() * 0.5f;
	screen.Set(half.x + half.x * place.x / place.z, half.y + half.y * place.y / place.z);
	return place.z > 0.0f;
}

void jpog::ConvertScreenCoordsToWorldCoords(const Toshi::TVector3& cameraPosition,
                                            const Toshi::TQuaternion& orientation, const Toshi::TVector2& screen,
                                            Toshi::TVector3& origin, Toshi::TVector3& direction)
{
	origin = cameraPosition;
	const Toshi::TVector2 half = GetRenderScreenSize() * 0.5f;
	const Toshi::TVector3 place((screen.x - half.x) / half.x, (screen.y - half.y) / half.y, 1.0f);
	Toshi::TQuaternion::RotateVector(direction, orientation, place);
	direction.Normalise();
}

float jpog::GetFarClip()
{
	return 100.0f;
}

bool jpog::IsMissionAction(int)
{
	return test::g_bMissionAction;
}

bool jpog::IsMissionSafari(int)
{
	return test::g_bMissionSafari;
}

ARootState* jpog::CreateSafariGame(AUnit& vehicle)
{
	test::g_pSafariGameVehicle = &vehicle;
	return test::g_makeSafariGame();
}

bool jpog::IsInSafariGame(const ARootState&, const AUnit& vehicle)
{
	return test::g_pSafariGameVehicle == &vehicle;
}

bool jpog::IsMissionTutorial(int)
{
	return test::g_bMissionTutorial;
}

void jpog::CreateFootstepSplash(const Toshi::TVector3&, const Toshi::TVector3&)
{
}

void jpog::CreateSparks(const Toshi::TVector3&)
{
}

void jpog::StopOwnedParticles(AUnit&)
{
}

void jpog::ShowFloatingName(const Toshi::TLString&, const Toshi::TGUIColour& colour, const Toshi::TVector3&)
{
	test::g_aFloatingTexts.push_back({colour.GetARGB(), 0.0f});
}

void jpog::ShowFloatingText(const Toshi::TLString&, const Toshi::TGUIColour& colour, const Toshi::TVector3&, float,
                            float height)
{
	test::g_aFloatingTexts.push_back({colour.GetARGB(), height});
}
