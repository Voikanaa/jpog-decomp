#include "game/ADinoAnalyserComponent.h"

#include "game/AAnimatableObject.h"
#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/ADinoInfo.h"
#include "game/ADrivesEnumeration.h"
#include "game/AFadeDist.h"
#include "game/AGeom.h"
#include "game/AParam.h"
#include "game/APhotoAlbum.h"
#include "game/APhotoAnalyser.h"
#include "game/APrim.h"
#include "game/ASteer.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitManager.h"
#include "game/ParkState.h"
#include "game/PhotoScoreSettings.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TPlane.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/math/TSphere.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <cmath>
#include <vector>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TLString;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TPlane;
using Toshi::TVector2;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(ADinoAnalyserComponent, APhotoAnalyserComponent)

float ADinoAnalyserComponent::sm_afScoreBias[BIAS_COUNT] = {1.0f, 1.0f, 0.6f, 0.8f, 1.0f, 0.7f, 0.0f, 0.5f, 0.5f};
float ADinoAnalyserComponent::sm_fRandomScoreScale = 0.3f;
float ADinoAnalyserComponent::sm_fFOVTolerance = 0.9022f;
float ADinoAnalyserComponent::sm_fFloatLife = 2.0f;
float ADinoAnalyserComponent::sm_fFloatDriftRate = -1.0f;
TVector3 ADinoAnalyserComponent::sm_avFloatOffets[FLOAT_COUNT] = {
    TVector3(0.0f, -2.0f, 0.0f), TVector3(0.0f, -1.0f, 0.0f), TVector3(0.0f, 0.0f, 0.0f)};
Toshi::TGUIColour ADinoAnalyserComponent::sm_oFloatColour;

namespace
{

constexpr unsigned int MAX_UNITS = 500;

// Of ADrivesEnumeration.
constexpr unsigned char DRIVE_IDLE = 1;
constexpr unsigned char DRIVE_HUNGER = 5;
constexpr unsigned char DRIVE_THIRST = 6;
constexpr unsigned char DRIVE_TERRITORY = 0xA;
constexpr unsigned char DRIVE_PLAY = 0xD;
constexpr unsigned char DRIVE_STRESS = 0x10;
constexpr unsigned char DRIVE_MUSTER = 0x19;

// Finds out whether a shape of a unit isn't entirely in front of one of the planes.
class ViewTest : public AGeom::ConstVisitor
{
public:
	ViewTest(TPlane* planes, int count) : m_pPlanes(planes), m_iCount(count) {}

	void Visit(const AGeom* geom, const ATransform& transform) override
	{
		if (m_bIsVisible || !geom->GetPrim())
			return;
		Toshi::TSphere sphere;
		geom->GetPrim()->GetBoundingSphere(sphere);
		const TVector3 position =
		    transform.AsBasisVector3(3); // Quirk `analyser-sphere`: the original ignores the sphere's own place
		const float furthest = -sphere.AsVector4().w;
		m_bIsVisible = std::none_of(m_pPlanes, m_pPlanes + m_iCount,
		                            [&](const TPlane& plane)
		                            {
			                            const float distance = static_cast<float>(
			                                static_cast<double>(TVector3::DotProduct(plane.GetNormal(), position)) -
			                                static_cast<double>(plane.GetD()));
			                            return furthest > distance;
		                            });
	}

	bool IsVisible() const { return m_bIsVisible; }

private:
	TPlane* m_pPlanes;
	int m_iCount;
	bool m_bIsVisible = false;
};

TPlane MakePlane(const TVector3& a, const TVector3& b, const TVector3& position)
{
	TVector3 normal;
	normal.CrossProduct(a, b);
	normal.Normalise();
	return TPlane(normal, TVector3::DotProduct(normal, position));
}

bool IsPlaying(const AUnitDinosaur& dinosaur, OBJECT_ANIM_STATES state)
{
	return dinosaur.GetAnimatableObject()->IsAnimStatePlaying(state, false);
}

} // namespace

ADinoAnalyserComponent::ADinoAnalyserComponent() = default;

ADinoAnalyserComponent::ADinoAnalyserComponent(float range, APhotoAnalyser* owner)
    : APhotoAnalyserComponent(range, owner)
{
}

ADinoAnalyserComponent::~ADinoAnalyserComponent() = default;

float ADinoAnalyserComponent::DetermineScore(const TVector2& position, const TVector2&, const float& fieldOfView)
{
	struct SeenDinosaur
	{
		TCString species;
		TCString state;
		APhotoAlbum::DinoImageState eState;
	};
	std::vector<SeenDinosaur> seen;

	m_fRange = AFadeDist::GetFadeNear(AFadeDist::TYPE_DINO);
	const ACamera& camera = *jpog::GetCameraManager()->GetActiveCamera();
	const TVector3 cameraPosition = camera.GetPosition();
	unsigned int count = 0;
	const AProxUnit* units = AUnitManager::GetUnitManager()->VicinityHashCompare(
	    position.GetVector3XZ(), m_fRange, count, false, MAX_UNITS, false, nullptr);
	m_oDinoScores = Toshi::TArray<DinoInfo>(10, 0);

	TVector3 facing;
	camera.GetFacing(facing);
	TPlane planes[PLANE_COUNT];
	CreateViewPlanes(planes, cameraPosition, 0.0f, m_fRange, fieldOfView, TVector3::VEC_NEGY, facing);

	APhotoAlbum& album = *GetOwner()->GetParentAlbum();
	const bool isViolenceWanted = (m_uiFlags & FLAG_VIOLENCE) != 0;
	float total = 0.0f;
	for (unsigned int i = 0; i < count; ++i)
	{
		if (!units[i].m_pUnit->IsDinosaur() || units[i].m_pUnit->IsUnitDead())
			continue;
		auto& dinosaur = static_cast<AUnitDinosaur&>(*units[i].m_pUnit);
		if (!IsDinosaurVisible(&dinosaur, planes) || (isViolenceWanted && !dinosaur.IsCarnivore()) ||
		    !dinosaur.GetAnimatableObject()->IsVisible())
			continue;
		TVector3 dinosaurPosition;
		dinosaur.GetSteer().GetPosition(dinosaurPosition);
		if (TVector3::Distance(cameraPosition, dinosaurPosition) > m_fRange)
			continue;
		TVector2 place;
		place.SetXZFromVector3(dinosaurPosition);
		const float distance = TVector2::Distance(place, position);
		if (distance < m_fFlashRange)
			dinosaur.PhotoFlashUnit();

		const unsigned char drive = dinosaur.GetCurrentDrive();
		TCString stateName(ADrivesEnumeration::GetName(drive));
		if (IsPlaying(dinosaur, OBJECT_ANIM_CHEW) || IsPlaying(dinosaur, OBJECT_ANIM_EAT))
			stateName = "Eat";
		else if (drive == DRIVE_HUNGER)
			stateName = dinosaur.IsCarnivore() ? "CarnivoreHunting" : "HerbivoreHunting";

		APhotoAlbum::DinoImageState state = APhotoAlbum::DINO_IMAGE_IDLE;
		if (IsDinoViolent(&dinosaur))
			state = APhotoAlbum::DINO_IMAGE_VIOLENT;
		else if (IsDinoDrinking(&dinosaur))
			state = APhotoAlbum::DINO_IMAGE_DRINKING;
		else if (IsDinoEating(&dinosaur))
			state = APhotoAlbum::DINO_IMAGE_EATING;
		else if (IsDinoSleeping(&dinosaur))
			state = APhotoAlbum::DINO_IMAGE_SLEEPING;
		else if (IsDinoHunting(&dinosaur))
			state = APhotoAlbum::DINO_IMAGE_HUNTING;
		else if (IsDinoPlaying(&dinosaur))
			state = APhotoAlbum::DINO_IMAGE_PLAYING;

		const ADinoInfo& info = *dinosaur.GetDinoInfo();
		const TCString& species = info.GetTypeName().GetCString();
		int taken = 0;
		float bias;
		if (!isViolenceWanted)
		{
			bias = sm_afScoreBias[BIAS_FULL_SCORE];
			if (album.HasTakenPhotoOfDinosaurType(species, taken, 0, -1))
				bias *= sm_afScoreBias[BIAS_ALREADY_SEEN];
			if (drive == DRIVE_IDLE)
				bias *= sm_afScoreBias[BIAS_DINO_IDLE];
		}
		else if (state == APhotoAlbum::DINO_IMAGE_VIOLENT)
			bias = 1.0f;
		else if (state == APhotoAlbum::DINO_IMAGE_EATING)
			bias = sm_afScoreBias[BIAS_CHEW_OR_EAT];
		else
			bias = 0.75f / TMath::Exp(distance / m_fRange * 3.0f);

		if (bias > TMath::FLOATEPSILON)
		{
			bias = static_cast<float>(static_cast<double>(jpog::GetGameRandom().GetFloat()) *
			                              static_cast<double>(sm_fRandomScoreScale) +
			                          static_cast<double>(bias));
			TMath::Clip(bias, 0.0f, 1.5f);
		}

		float score;
		if (isViolenceWanted)
		{
			score = bias * m_fScoreMultiplier;
			if (album.HasTakenPhotoOfDinosaurType(species, taken, 0, -1) &&
			    album.HasTakenPhotoOfDinosaurType(species, stateName, taken) && taken > 1)
				score *= 0.5f;
			score = std::max(score, 3.0f);
		}
		else
		{
			const float worth = static_cast<float>(info.GetWorth()) / 5.0f;
			score = static_cast<float>(static_cast<double>(bias) * static_cast<double>(worth) *
			                           static_cast<double>(m_fScoreMultiplier));
		}

		const int points = TMath::RoundToInt(score);
		total += static_cast<float>(points);
		seen.push_back({species, stateName, state});
		TLString name = dinosaur.GetScreenName();
		AddDinoScoreInfo(name, points);
	}

	for (const SeenDinosaur& dinosaur : seen)
		album.AddDinosaurToCurrentPhoto(dinosaur.species, dinosaur.state, dinosaur.eState);
	return total;
}

void ADinoAnalyserComponent::SetParam(const AParams& params, AParams&)
{
	const TCString& name = params.GetParam(0).GetString();
	if (name.CompareNoCase("FlashRange", -1) == 0)
		m_fFlashRange = params.GetParam(1).GetFloat();
	const bool isAdded = name.CompareNoCase("AddBias", -1) == 0;
	if (!isAdded && name.CompareNoCase("RemoveBias", -1) != 0)
		return;
	if (params.GetParam(1).GetString().CompareNoCase("Violence", -1) != 0)
		return;
	if (isAdded)
		m_uiFlags |= FLAG_VIOLENCE;
	else
		m_uiFlags &= ~static_cast<unsigned int>(FLAG_VIOLENCE);
}

void ADinoAnalyserComponent::LoadAnalyserSettings()
{
	static constexpr const char* BIAS_NAMES[BIAS_COUNT] = {
	    "FullScoreBias",  "ChewOrEatBias",          "HuntingBias",
	    "TerritoryBias",  "AttackJeepBias",         "DinoStressedBias",
	    "NonViolentBias", "AlreadySeenScaleFactor", "DinoIdleScaleFactor"};

	const jpog::PhotoScoreSettings settings("DinoAnalyserComponent");
	for (int i = 0; i < BIAS_COUNT; ++i)
		settings.Read(BIAS_NAMES[i], sm_afScoreBias[i]);
	settings.Read("RandomScoreScale", sm_fRandomScoreScale);
	settings.Read("AnalyserRange", m_fRange);
	float tolerance = 0.0f;
	settings.Read("FOVTolerance", tolerance); // in degrees
	if (tolerance != 0.0f)
		sm_fFOVTolerance =
		    static_cast<float>(static_cast<double>(tolerance) * (static_cast<double>(TMath::PI) / 180.0));
}

const Toshi::TArray<ADinoAnalyserComponent::DinoInfo>& ADinoAnalyserComponent::GetDinoScoreArray() const
{
	return m_oDinoScores;
}

bool ADinoAnalyserComponent::IsDinoDrinking(AUnitDinosaur* dinosaur)
{
	return (dinosaur->GetCurrentDrive() == DRIVE_THIRST && dinosaur->IsInWaterArea(AParams()).GetBool()) ||
	       IsPlaying(*dinosaur, OBJECT_ANIM_DRINK);
}

bool ADinoAnalyserComponent::IsDinoEating(AUnitDinosaur* dinosaur)
{
	return IsPlaying(*dinosaur, OBJECT_ANIM_CHEW) || IsPlaying(*dinosaur, OBJECT_ANIM_EAT) ||
	       IsPlaying(*dinosaur, OBJECT_ANIM_GRAB) || IsPlaying(*dinosaur, OBJECT_ANIM_SHAKE);
}

bool ADinoAnalyserComponent::IsDinoViolent(AUnitDinosaur* dinosaur)
{
	const bool isAttacking = IsPlaying(*dinosaur, OBJECT_ANIM_SNAP) || IsPlaying(*dinosaur, OBJECT_ANIM_ATK) ||
	                         IsPlaying(*dinosaur, OBJECT_ANIM_HBUT);
	AUnit* target = dinosaur->GetTargetedUnit();
	return isAttacking || (target != nullptr && target->IsVehicle());
}

bool ADinoAnalyserComponent::IsDinoPlaying(AUnitDinosaur* dinosaur)
{
	const unsigned char drive = dinosaur->GetCurrentDrive();
	return TCString(ADrivesEnumeration::GetName(drive)).CompareNoCase("Social", -1) == 0 || drive == DRIVE_PLAY;
}

bool ADinoAnalyserComponent::IsDinoHunting(AUnitDinosaur* dinosaur)
{
	const unsigned char drive = dinosaur->GetCurrentDrive();
	return (drive == DRIVE_MUSTER || drive == DRIVE_HUNGER || drive == DRIVE_STRESS || drive == DRIVE_TERRITORY) &&
	       dinosaur->IsCarnivore();
}

bool ADinoAnalyserComponent::IsDinoSleeping(AUnitDinosaur* dinosaur)
{
	return IsPlaying(*dinosaur, OBJECT_ANIM_SLEEP);
}

void ADinoAnalyserComponent::AddDinoScoreInfo(TLString& name, int score)
{
	for (int i = 0; i < m_oDinoScores.GetNumElements(); ++i)
	{
		DinoInfo& info = m_oDinoScores[i];
		if (info.sName == name)
		{
			info.iScore += score;
			++info.iCount;
			return;
		}
	}
	m_oDinoScores.Push(DinoInfo{name, score, 1});
}

bool ADinoAnalyserComponent::IsDinosaurVisible(AUnitDinosaur* dinosaur, TPlane* planes)
{
	ViewTest test(planes, PLANE_COUNT);
	dinosaur->GetCollisionGeom()->Traverse(test, ATransform(Toshi::TMatrix44::IDENTITY));
	return test.IsVisible();
}

void ADinoAnalyserComponent::CreateViewPlanes(TPlane* planes, const TVector3& position, float nearDistance,
                                              float farDistance, float fieldOfView, const TVector3& up,
                                              const TVector3& facing)
{
	TVector3 side;
	side.CrossProduct(up, facing);
	const float angle = fieldOfView * 0.5f;
	const auto cosine = static_cast<float>(std::cos(static_cast<double>(angle)));
	const auto sine = static_cast<float>(std::sin(static_cast<double>(angle)));
	const TVector3 middle = facing * cosine;

	planes[0] = TPlane(facing, TVector3::DotProduct(facing, position + facing * nearDistance));
	const TVector3 back = facing * -1.0f;
	planes[1] = TPlane(back, TVector3::DotProduct(back, position + facing * farDistance));
	planes[2] = MakePlane(middle + side * sine, up, position);
	planes[3] = MakePlane(side * sine - middle, up, position);
	planes[4] = MakePlane(side, middle + up * sine, position);
	planes[5] = MakePlane(side, up * sine - middle, position);
}
