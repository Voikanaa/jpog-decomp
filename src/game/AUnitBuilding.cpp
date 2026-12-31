#include "game/AUnitBuilding.h"

#include "game/AAccessor.h"
#include "game/AAnimatableObject.h"
#include "game/ABuildingAnimation.h"
#include "game/ACommonBuildingComponent.h"
#include "game/AConstants.h"
#include "game/AEnclosureAnalyser.h"
#include "game/AEnvironmentManager.h"
#include "game/AFollowState.h"
#include "game/AGUISystem.h"
#include "game/AGameDialog.h"
#include "game/AInteriorNetwork.h"
#include "game/ALensFlareParticles.h"
#include "game/AMessagePopupState.h"
#include "game/AMissionController.h"
#include "game/AModalDialogState.h"
#include "game/AParkEventSystem.h"
#include "game/AParkManager.h"
#include "game/AParkTime.h"
#include "game/ARootStateController.h"
#include "game/ASaveData.h"
#include "game/ASoundManager.h"
#include "game/ASteer.h"
#include "game/AStructureSummaryDialog.h"
#include "game/AUnitAestheticBoostEffect.h"
#include "game/AUnitDialog.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitInfoState.h"
#include "game/AUnitManager.h"
#include "game/AUnitOrders.h"
#include "game/AVisComponent.h"
#include "game/AWallManager.h"
#include "game/ParkState.h"
#include "game/UnitLink.h"
#include "ppropertyparser/PPropertyValue.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <cmath>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TLString;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TSystem;
using Toshi::TVector2;
using Toshi::TVector3;

JPOG_DEFINE_CLASS_COMMON_WITH_VERSION(AUnitBuilding, AVisibleUnit, 0x50000)
JPOG_DEFINE_CREATE_FUNCTIONS(AUnitBuilding)

AUnitOrders* AUnitBuilding::ms_poUnitOrders = nullptr;
AAccessorTable AUnitBuilding::sm_oAccessorTable;

namespace
{

// Our names.
constexpr float WORKING_HEALTH = 0.5f; // below it the building stops working
constexpr float TREE_DISTANCE = 160.0f;
constexpr int EVENT_CLEAR = 0x95; // ends the other events of the unit
constexpr int EVENT_DAMAGED = 0x18;
constexpr int EVENT_STOPPED_WORKING = 0x19;

// The numbers that the dialogs know the values by.
enum BuildingStatistic : int
{
	STATISTIC_HEALTH = 1,
	STATISTIC_DIRT = 8,
	STATISTIC_VIOLENT = 0xE,
	STATISTIC_NON_VIOLENT,
	STATISTIC_ENVIRONMENTAL,
	STATISTIC_EXPERIENCE
};

int RoundToPercent(float value)
{
	return TMath::RoundToInt(100.0f * value);
}

// In a section named after the animation's class.
void SaveAnimation(ASaveData& data, ABuildingAnimation& animation)
{
	const char* name = animation.GetClass().GetName();
	data.StartSubSection(name);
	animation.Serialise(data);
	data.EndSubSection(name);
}

void LoadAnimation(ASaveData& data, ABuildingAnimation& animation)
{
	const char* name = animation.GetClass().GetName();
	if (data.GetFileType() == ASaveData::SAVEFILE_TEXT && !data.IsLabelValid(name))
		return;
	data.StartSubSection(name);
	animation.Deserialise(data);
	data.EndSubSection(name);
}

} // namespace

void AUnitBuilding::InitialiseStatic()
{
	sm_oAccessorTable.Initialise(AUnit::StaticGetAccessorTable());
	const auto add = [](const char* name, void (AUnitBuilding::*get)(PPropertyValue&),
	                    void (AUnitBuilding::*set)(const PPropertyValue&) = nullptr,
	                    void(AUnitBuilding::* modify)(const PPropertyValue&) = nullptr)
	{
		sm_oAccessorTable.AddAccessor(name, static_cast<AAccessor::GetMethod>(get),
		                              static_cast<AAccessor::SetMethod>(set), nullptr,
		                              static_cast<AAccessor::SetMethod>(modify));
	};
	add("AestheticActive", &AUnitBuilding::GetAestheticEffectActive, &AUnitBuilding::SetAestheticEffectActive);
	add("AestheticMonthlyCost", &AUnitBuilding::GetAestheticEffectMonthlyCost);
	add("JumpToLinkedBuilding", nullptr, nullptr, &AUnitBuilding::JumpToLinkedBuilding);
	add("Heading", &AUnitBuilding::GetBuildingHeading);
	StaticGetOrders();
	ABuildingParticles::LoadSettings();
}

void AUnitBuilding::DeinitialiseStatic()
{
}

// Orders

AUnitOrders* AUnitBuilding::GetOrders()
{
	return StaticGetOrders();
}

AUnitOrders* AUnitBuilding::StaticGetOrders()
{
	if (!ms_poUnitOrders)
	{
		ms_poUnitOrders = new AUnitOrders(*AUnit::StaticGetOrders());
		InsertOrders();
	}
	return ms_poUnitOrders;
}

void AUnitBuilding::InsertOrders()
{
	const auto add = [](int type, const char* name, int label, AUnitOrder::Hack::Function isAllowed,
	                    AUnitOrder::Hack::Function execute)
	{
		AUnitOrder::Hack functions = {isAllowed, execute};
		ms_poUnitOrders->AddOrder(static_cast<AUnitOrder::Type>(type), TSystem::GetCStringPool()->Get(name),
		                          TSystem::GetLocale()->Get(label), TSystem::GetLocale()->Get(label + 1), functions);
	};
	const auto isSummaryAllowed =
	    static_cast<AUnitOrder::Hack::Function>(&AUnitBuilding::IsOrderAllowed_StructureSummary);
	const auto executeSummary = static_cast<AUnitOrder::Hack::Function>(&AUnitBuilding::ExecuteOrder_StructureSummary);
	add(0x20, "Order_Info", 0x2C04, &AUnit::IsOrderAllowed_Info, &AUnit::ExecuteOrder_Info);
	add(0x23, "Order_StructureSummary", 0x2C00, isSummaryAllowed, executeSummary);
	add(0x43, "Order_StructureSummary", 0x2C00, isSummaryAllowed, executeSummary);
	add(0x22, "Order_Maintenance", 0x2C06, &AUnit::IsOrderAllowed_Maintenance, &AUnit::ExecuteOrder_Maintenance);
	add(0x42, "Order_Maintenance", 0x2C06, &AUnit::IsOrderAllowed_Maintenance, &AUnit::ExecuteOrder_Maintenance);
}

bool AUnitBuilding::IsOrderAllowed_StructureSummary()
{
	return true;
}

bool AUnitBuilding::ExecuteOrder_StructureSummary()
{
	jpog::GetRootStateController().GetCurrentGameState().TransferControl(
	    new AModalDialogState(&AStructureSummaryDialog::m_sClass));
	AGameDialog* dialog = AGUISystem::GetGUISystem()->GetCachedGameDialog(&AStructureSummaryDialog::m_sClass);
	static_cast<AStructureSummaryDialog*>(dialog)->SelectStructure(this);
	return true;
}

ARootState* AUnitBuilding::CreateJumpToUnitState()
{
	return new AUnitInfoState(m_pProxy);
}

// What the dialogs show

AGameDialog* AUnitBuilding::GetDialog() const
{
	AUnitBuilding* self = const_cast<AUnitBuilding*>(this);
	AUnitBuilding* master = self->GetMasterBuilding();
	if (master != this)
		return master->GetDialog();

	AGUISystem* gui = AGUISystem::GetGUISystem();
	TPCString name;
	if (m_pTypeInfo->GetUnitAttribute(name, "GUIDialog", "Unit"))
	{
		if (const TClass* dialog = TClass::Find(name.GetCString().GetString(0), &AGameDialog::m_sClass))
			return gui->GetCachedGameDialog(dialog);
	}
	return gui->GetCachedBuildingDialog(m_pTypeInfo);
}

void AUnitBuilding::FillAccessorCollection(AAccessorCollection& collection)
{
	AUnitBuilding* master = GetMasterBuilding();
	if (master != this)
		master->FillAccessorCollection(collection);
	else
		AVisibleUnit::FillAccessorCollection(collection);
}

// The numbers of the values don't depend on `count` and `max`, which aren't used.
void AUnitBuilding::GetStats(Statistic* statistics, float* values, unsigned int*, int) const
{
	const auto* common = static_cast<const ACommonBuildingComponent*>(GetComponent(ACommonBuildingComponent::m_sClass));
	AUnitBuilding& self = *const_cast<AUnitBuilding*>(this);
	auto* attraction = static_cast<AVisComponent*>(self.GetComponent(AVisComponent::m_sClass));
	AUnitBuilding* linked = self.GetLinkedBuilding();
	if (!attraction && linked)
		attraction = static_cast<AVisComponent*>(linked->GetComponent(AVisComponent::m_sClass));

	const auto set = [statistics, values](int index, BuildingStatistic statistic, float value)
	{
		statistics[index] = static_cast<Statistic>(statistic);
		values[index] = value;
	};
	set(0, STATISTIC_HEALTH, common->GetHealthRatio());
	set(1, STATISTIC_DIRT, 1.0f - common->GetCleanliness());
	AEnclosureAnalyser* analyser = attraction ? attraction->GetEnclosureAnalyser() : nullptr;
	if (!analyser)
		return;

	const AHQualities& qualities = analyser->GetCurrentQualities();
	set(2, STATISTIC_ENVIRONMENTAL, qualities.GetValueCapped(AQualities::QUALITY_ENVIRONMENTAL));
	set(3, STATISTIC_NON_VIOLENT, qualities.GetValueCapped(AQualities::QUALITY_NON_VIOLENT));
	set(4, STATISTIC_VIOLENT, qualities.GetValueCapped(AQualities::QUALITY_VIOLENT));
	const float oldScore = values[8];
	const float score = analyser->GetExperienceScore();
	set(8, STATISTIC_EXPERIENCE, score);
	if (RoundToPercent(oldScore) == RoundToPercent(score))
		return;
	ARootState& state = jpog::GetRootStateController().GetCurrentGameState();
	if (state.IsA(AUnitInfoState::m_sClass))
	{
		if (AGameDialog* dialog = static_cast<AUnitInfoState&>(state).GetActiveDialog())
			dialog->ForceUpdateFields();
	}
}

TLString AUnitBuilding::Imp_GetScreenName() const
{
	Toshi::TWString name;
	name.Format(Toshi::TWString("%s %i").GetString(0), m_pTypeInfo->GetScreenName().GetLocalisedString().GetString(0),
	            static_cast<int>(const_cast<AUnitBuilding*>(this)->GetUnitCountIdentifier()));
	return TSystem::GetLocale()->GetTemporary(name);
}

bool AUnitBuilding::LoadUnitVariables()
{
	return AUnit::LoadUnitVariables();
}

bool AUnitBuilding::DoesHaveUnitCountIdentifier()
{
	return true;
}

void AUnitBuilding::SetUnitCountIdentifier(unsigned int identifier)
{
	m_uiUnitCountIdentifier = identifier;
}

unsigned int AUnitBuilding::GetUnitCountIdentifier()
{
	return m_uiUnitCountIdentifier;
}

bool AUnitBuilding::IsUnitDead() const
{
	return false;
}

// Saved games

bool AUnitBuilding::IsSerialiseable()
{
	return true;
}

void AUnitBuilding::SerialiseSteeringObject(ASaveData&)
{
}

void AUnitBuilding::DeserialiseSteeringObject(ASaveData&)
{
}

bool AUnitBuilding::Serialise(ASaveData& data)
{
	AVisibleUnit::Serialise(data);
	TVector3 position;
	TVector3 direction;
	GetSteer().GetPosition(position);
	data.PutValue("Pos", position);
	GetSteer().GetFacingDir(direction);
	data.PutValue("Dir", direction);
	data.PutValue("BuildingClosed", m_bIsClosed);
	data.PutValue("UpdateTempTime", m_fTemptationTime);
	data.PutValue("OverrideStatus", m_uiOverrideFlags);
	data.PutValue("AestheticEffectOn", m_pAestheticEffect && m_pAestheticEffect->IsActive());
	AUnitManager::GetUnitManager()->SerialiseUnitProxy(data, m_pLinkedBuilding);

	for (int i = 0; i < m_iNumNetworks; ++i)
	{
		data.StartSubSection("InteriorNetwork");
		m_pNetworks[i].Serialise(data);
		data.EndSubSection("InteriorNetwork");
	}
	for (int i = 0; i < m_iNumAnimations; ++i)
	{
		if (m_apAnimations[i]->DoesSerialise())
			SaveAnimation(data, *m_apAnimations[i]);
	}
	SerialiseComponents(data);
	return true;
}

bool AUnitBuilding::Deserialise(ASaveData& data)
{
	m_bIsDeserialising = true;
	const int version = data.GetClassVersionMajor(m_sClass);
	AVisibleUnit::Deserialise(data);
	TVector3 position;
	TVector3 direction;
	data.GetValue("Pos", position);
	data.GetValue("Dir", direction);
	data.GetValue("BuildingClosed", m_bIsClosed);
	data.GetValue("UpdateTempTime", m_fTemptationTime);
	m_uiOverrideFlags = 0;
	signed char status = 0; // the original leaves it unset
	if (version <= 2)
	{
		data.GetValue("UIStatus", status);
		if (status == 1)
			SetOverrideFlag(OVERRIDE_PLAYER);
	}
	else
	{
		data.GetValue("OverrideStatus", m_uiOverrideFlags);
	}
	if (version <= 3)
		data.GetValue("Status", status);
	bool isEffectActive = false;
	if (version >= 5)
		data.GetValue("AestheticEffectOn", isEffectActive);
	AUnitManager::GetUnitManager()->DeserialiseUnitProxy(data, m_pLinkedBuilding);

	// InitialiseBuilding turns the model by a quarter.
	direction.RotateY(TMath::PI / 180.0f * 90.0f);
	InitialiseUnit(position, direction);

	for (int i = 0; i < m_iNumNetworks; ++i)
	{
		data.StartSubSection("InteriorNetwork");
		m_pNetworks[i].Deserialise(data);
		data.EndSubSection("InteriorNetwork");
	}
	for (int i = 0; i < m_iNumAnimations; ++i)
	{
		if (version < 2 || m_apAnimations[i]->DoesSerialise())
			LoadAnimation(data, *m_apAnimations[i]);
	}
	DeserialiseExistingComponents(data);
	m_bIsDeserialising = false;
	if (m_pAestheticEffect)
	{
		PPropertyValue value;
		value.SetBoolean(isEffectActive);
		SetAestheticEffectActive(value);
	}
	ChangeHealth(0);
	return true;
}

void AUnitBuilding::PostDeserialiseLink()
{
	AVisibleUnit::PostDeserialiseLink();
	if (IsDamagedStopWorking())
		SetOverrideFlag(OVERRIDE_DAMAGED);
	if (!m_bIsOnFence)
		return;

	TVector3 position;
	TVector3 direction;
	GetSteer().GetPosition(position);
	AWallManager& walls = *AParkManager::GetWallManager();
	AWallUnitNode* wall =
	    walls.GetWall(TMath::RoundToInt(position.x), TMath::RoundToInt(position.z), static_cast<eWallDirEnum>(0), true);
	if (!wall)
		return; // the original looks for the closest one, but does nothing with it
	GetSteer().GetFacingDir(direction);
	const TVector3& wallFacing = wall->GetFacing();
	const bool isTurned = std::fabs(wallFacing.x - direction.x) > TMath::FLOATEPSILON ||
	                      std::fabs(wallFacing.z - direction.z) > TMath::FLOATEPSILON;
	const TCString& type = m_pTypeInfo->GetTypeName().GetCString();
	if (type.CompareNoCase("safari", -1) == 0)
		walls.ChangeWallIntoAddon(wall, AWallManager::WALLADDON_SAFARI, isTurned, this);
	else if (type.CompareNoCase("vent", -1) == 0)
		walls.ChangeWallIntoAddon(wall, AWallManager::WALLADDON_VENT, isTurned, this);
	else if (type.CompareNoCase("gate", -1) == 0)
		walls.ChangeWallIntoAddon(wall, AWallManager::WALLADDON_GATE, isTurned, this);
}

// Position

// `facing` is the direction in which the building faces, but its steering is turned by a quarter from that.
void AUnitBuilding::InitialiseUnit(const TVector3& position, const TVector3& facing)
{
	InitialiseBuilding(position, ConvertVectorToFacing(facing));
	AUnitManager::GetUnitManager()->ForceHashUnit(*this);
}

void AUnitBuilding::SetPosition(const TVector3&)
{
}

void AUnitBuilding::SetFacing(const TVector3&)
{
}

const TVector3& AUnitBuilding::ConvertFacingToVector(FacingDirection facing)
{
	static const TVector3* const s_apDirections[FACING_COUNT] = {
	    &TVector3::VEC_NEGZ,     &TVector3::VEC_POSX,     &TVector3::VEC_POSZ,     &TVector3::VEC_NEGX,
	    &TVector3::VEC_POSXPOSZ, &TVector3::VEC_POSXNEGZ, &TVector3::VEC_NEGXPOSZ, &TVector3::VEC_NEGXNEGZ};
	return static_cast<unsigned int>(facing) < FACING_COUNT ? *s_apDirections[facing] : TVector3::VEC_ZERO;
}

AUnitBuilding::FacingDirection AUnitBuilding::ConvertVectorToFacing(const TVector3& direction)
{
	int closest = 0;
	float best = 0.0f;
	for (int i = 0; i < FACING_COUNT; ++i)
	{
		const float similarity =
		    TVector3::DotProduct(direction, ConvertFacingToVector(static_cast<FacingDirection>(i)));
		if (best < similarity)
		{
			best = similarity;
			closest = i;
		}
	}
	return static_cast<FacingDirection>(closest);
}

const TVector2& AUnitBuilding::GetHalfFootPrint()
{
	return m_vHalfFootPrint;
}

TVector2 AUnitBuilding::GetFootPrintCentre()
{
	const TVector3 position = GetSteer().GetPosition();
	return TVector2(position.x + m_vCentreOffset.x, position.z + m_vCentreOffset.y);
}

int AUnitBuilding::GetUIFootPrintX()
{
	return m_iUIFootPrintX;
}

int AUnitBuilding::GetUIFootPrintY()
{
	return m_iUIFootPrintY;
}

bool AUnitBuilding::IsSteeringObstructed(unsigned int x, unsigned int z)
{
	const ATerrainFootprintObstructionData* mask = m_pTypeInfo->GetTerrainFootprintObstructionData(m_eFacing);
	if (!mask)
		return true;
	const TVector3 position = GetSteer().GetPosition();
	const int cellX = (static_cast<int>(x) - TMath::RoundToInt(-m_vHalfFootPrint.x + position.x)) / 4;
	const int cellZ = (static_cast<int>(z) - TMath::RoundToInt(-m_vHalfFootPrint.y + position.z)) / 4;
	return mask->m_aucObstructed[cellX][cellZ] != 0;
}

TVector2 AUnitBuilding::GetRestPoint()
{
	return m_vRestPoint;
}

void AUnitBuilding::GetHelipadPosition(TVector3& position, TVector3& forward, int index) const
{
	if (index < m_aHelipads.GetNumElements())
	{
		position = m_aHelipads[index].m_vPosition;
		forward = m_aHelipads[index].m_vForward;
	}
	else
	{
		position = m_pSteer->GetPosition();
		forward = m_pSteer->GetFacingDir();
	}
}

bool AUnitBuilding::IsBuildingOnFence()
{
	return m_bIsOnFence;
}

void AUnitBuilding::AddToTerrainScore()
{
	float score = 0.0f;
	if (!m_pTypeInfo->GetUnitAttribute(score, "TerScore", "UnitSpecific"))
		return;
	TVector3 position;
	GetSteer().GetPosition(position);
	const int x = TMath::RoundToInt(position.x);
	const int z = TMath::RoundToInt(position.z);
	const int halfWidth = m_iUIFootPrintX << (ASimJPTerrain::s_uiTerrainUIShift - 1);
	const int halfDepth = m_iUIFootPrintY << (ASimJPTerrain::s_uiTerrainUIShift - 1);
	AParkManager::GetEnvironmentManager()->AddToTerrainScore(x - halfWidth, z - halfDepth, x + halfWidth, z + halfDepth,
	                                                         score);
}

// How it looks

void AUnitBuilding::GetSceneGraphType(bool& hasShadow, int& kind)
{
	hasShadow = false;
	kind = 0;
}

void AUnitBuilding::SetVisible(bool isVisible)
{
	if (GetAnimatableObject()->IsVisible() == isVisible)
		return;
	SetRender(isVisible);
	AVisibleUnit::SetVisible(isVisible);
}

void AUnitBuilding::SetRender(bool isRendered)
{
	AVisibleUnit::SetRender(isRendered);
	for (ABuildingParticlesNode* node = m_oParticles.Begin(); node != m_oParticles.End(); node = node->Next())
		node->m_oParticles.SetRender(isRendered);

	if (!isRendered)
	{
		if (m_bAreTreesAdded)
		{
			m_bAreTreesAdded = false;
			AParkManager::GetTreeManager()->RemoveBuildingTrees(m_oTrees);
		}
		if (m_pLensFlares)
		{
			m_pLensFlares->FadeOut(2.0f);
			m_pLensFlares = nullptr;
		}
		return;
	}

	TVector3 position;
	GetSteer().GetPosition(position);
	if (TVector3::DistanceSq(jpog::GetCameraPosition(), position) >= TREE_DISTANCE * TREE_DISTANCE)
		return;
	if (!m_bAreTreesAdded)
	{
		m_bAreTreesAdded = true;
		AParkManager::GetTreeManager()->AddBuildingTrees(m_oTrees);
	}
	InitLensFlares(false);
}

void AUnitBuilding::OnRenderChange(bool isRendered)
{
	AVisibleUnit::OnRenderChange(isRendered);
	for (int i = 0; i < m_iNumAnimations; ++i)
		m_apAnimations[i]->OnRenderChange(isRendered);
}

void AUnitBuilding::SetLightingNode(Toshi::TLightingNode* node)
{
	SetLightingNodeAux(node);
	if (AUnitBuilding* linked = GetLinkedBuilding())
		linked->SetLightingNodeAux(node);
}

void AUnitBuilding::SetLightingNodeAux(Toshi::TLightingNode* node)
{
	AVisibleUnit::SetLightingNode(node);
	for (int i = 0; i < m_iNumAnimations; ++i)
		m_apAnimations[i]->SetLightingNode(node);
}

ABuildingAnimation& AUnitBuilding::GetBuildingAnimation(int index)
{
	return *m_apAnimations[index];
}

int AUnitBuilding::GetBuildingAnimIndexForAnimName(const TCString& name)
{
	for (int i = 0; i < m_iNumAnimations; ++i)
	{
		if (m_apAnimations[i] && m_apAnimations[i]->DoesMatchAnimationName(name))
			return i;
	}
	return -1;
}

Toshi::TQList<ATreeManager::ATreeNode>& AUnitBuilding::GetTreeList()
{
	return m_oTrees;
}

Toshi::TNodeList<ABuildingParticlesNode>& AUnitBuilding::GetBuildingParticles()
{
	return m_oParticles;
}

// Updates

void AUnitBuilding::Imp_UpdateControl(float time)
{
	AVisibleUnit::Imp_UpdateControl(time);
	m_fTemptationTime += time;
	if (m_fTemptationTime > AConstants::GetFloatConstant(AConstantTypes::BldUpdateTemptationPeriod))
	{
		m_fTemptationTime = 0.0f;
		UpdateBuildingTemptations();
	}
	for (int i = 0; i < m_iNumAnimations; ++i)
		m_apAnimations[i]->Update(time);
	if (m_pAestheticEffect && AParkManager::GetParkTime()->IsNewMonth())
	{
		GetCommonBuildingComponent()->HaveExpense(static_cast<int>(m_pAestheticEffect->GetMonthlyCost()),
		                                          APlayerInfo::MONEY_UPKEEP);
	}
}

void AUnitBuilding::Imp_UpdateAesthetics(float time)
{
	AVisibleUnit::Imp_UpdateAesthetics(time);
	for (ABuildingParticlesNode* node = m_oParticles.Begin(); node != m_oParticles.End(); node = node->Next())
		node->m_oParticles.Update(time);
}

// Linked buildings

AUnitBuilding::BuildingType AUnitBuilding::GetBuildingType()
{
	return m_eBuildingType;
}

AUnitBuilding* AUnitBuilding::GetLinkedBuilding()
{
	return static_cast<AUnitBuilding*>(GetUnitFromProxy(m_pLinkedBuilding));
}

AUnitBuilding* AUnitBuilding::GetMasterBuilding()
{
	AUnitBuilding* master = m_eBuildingType == BUILDING_SLAVE ? GetLinkedBuilding() : nullptr;
	return master ? master : this;
}

void AUnitBuilding::LinkBuildings(AUnitBuilding& first, AUnitBuilding& second)
{
	first.LinkBuilding(second);
	second.LinkBuilding(first);
}

void AUnitBuilding::LinkBuilding(AUnitBuilding& building)
{
	m_pLinkedBuilding = building.m_pProxy;
}

// Health

ACommonBuildingComponent* AUnitBuilding::GetCommonBuildingComponent()
{
	return static_cast<ACommonBuildingComponent*>(GetComponent(0));
}

const ACommonBuildingComponent* AUnitBuilding::GetCommonBuildingComponent() const
{
	return static_cast<const ACommonBuildingComponent*>(GetComponent(0));
}

float AUnitBuilding::GetHealthRatio()
{
	return GetCommonBuildingComponent()->GetHealthRatio();
}

bool AUnitBuilding::IsPerfectHealth()
{
	const ACommonBuildingComponent& component = *GetCommonBuildingComponent();
	return component.GetHealth() >= component.GetMaxHealth();
}

bool AUnitBuilding::IsDamagedStopWorking()
{
	return GetHealthRatio() < WORKING_HEALTH;
}

void AUnitBuilding::HurtUnit(float amount, UnitHurtType, AUnit*)
{
	if (AMissionController::GetInstance()->IsMissionSiteB(-1))
		return;
	ChangeHealth(-(amount < 0.0f ? GetCommonBuildingComponent()->GetMaxHealth() : TMath::RoundToInt(amount)));
	if (IsDamagedStopWorking())
		SetOverrideFlag(OVERRIDE_DAMAGED);
}

void AUnitBuilding::HealUnit(float amount, UnitHealType, AUnit*)
{
	ChangeHealth(amount < 0.0f ? GetCommonBuildingComponent()->GetMaxHealth() : TMath::RoundToInt(amount));
	if (!IsDamagedStopWorking())
		ClearOverrideFlag(OVERRIDE_DAMAGED);
}

void AUnitBuilding::ChangeHealth(int change)
{
	const bool wasWorking = !IsDamagedStopWorking();
	const bool wasPerfect = IsPerfectHealth();
	ACommonBuildingComponent& component = *GetCommonBuildingComponent();
	component.ChangeHealth(change);
	for (ABuildingParticlesNode* node = m_oParticles.Begin(); node != m_oParticles.End(); node = node->Next())
		node->m_oParticles.SetHealth(component.GetHealth());

	if (wasWorking && IsDamagedStopWorking())
	{
		SendDamageReminderEvent();
		OnDamagedStopWorkingStateChanged(false);
	}
	else if (wasPerfect && !IsPerfectHealth())
	{
		SendDamageReminderEvent();
	}
	if (!wasWorking && !IsDamagedStopWorking())
	{
		AParkManager::GetParkEventSystem()->AddUnitEvent(EVENT_CLEAR, m_pProxy);
		OnDamagedStopWorkingStateChanged(true);
		ClearOverrideFlag(OVERRIDE_DAMAGED);
	}
}

void AUnitBuilding::OnDamagedStopWorkingStateChanged(bool)
{
}

void AUnitBuilding::SendDamageReminderEvent()
{
	if (IsDamagedStopWorking())
		SendBuildingEvent(EVENT_STOPPED_WORKING);
	else if (!IsPerfectHealth())
		SendBuildingEvent(EVENT_DAMAGED);
}

void AUnitBuilding::SendBuildingEvent(int event)
{
	AParkEventSystem& events = *AParkManager::GetParkEventSystem();
	events.AddUnitEvent(EVENT_CLEAR, m_pProxy);
	if (events.GetParkEventInfo(event)->m_aValues.GetNumElements() == 0)
	{
		events.AddUnitEvent(event, m_pProxy);
		return;
	}
	events.AddUnitEvent(event, m_pProxy, PPropertyValue(m_pTypeInfo->GetScreenName()),
	                    PPropertyValue(static_cast<int>(GetUnitCountIdentifier())));
}

void AUnitBuilding::TriggerDamagedStopWorkingPopup()
{
	Toshi::TLocale& locale = *TSystem::GetLocale();
	const auto none = static_cast<AGUICommands::eSimJPCommandEnum>(0);
	jpog::GetRootStateController().GetCurrentGameState().TransferControl(
	    new AMessagePopupState(locale.Get(0x105F), locale.Get(0x1060), true,
	                           static_cast<AGUICommands::eSimJPCommandEnum>(3), none, none, none, false, 60.0f));
}

// Whether it is open

bool AUnitBuilding::IsBuildingClosed()
{
	return m_bIsClosed;
}

bool AUnitBuilding::SetBuildingClosed(bool isClosed)
{
	const bool isPossible = isClosed || !IsForcedClosed();
	m_bIsClosed = isClosed || !isPossible;
	return isPossible;
}

bool AUnitBuilding::IsForcedClosed()
{
	return (m_uiOverrideFlags & OVERRIDE_CLOSED) != 0;
}

void AUnitBuilding::SetOverrideFlag(OverrideStatus flag)
{
	m_uiOverrideFlags |= static_cast<unsigned char>(flag);
	if (IsForcedClosed())
		SetBuildingClosed(true);
}

void AUnitBuilding::ClearOverrideFlag(OverrideStatus flag)
{
	const bool wasForcedClosed = IsForcedClosed();
	m_uiOverrideFlags &= static_cast<unsigned char>(~flag);
	if (wasForcedClosed && !IsForcedClosed())
		SetBuildingClosed(false);
}

bool AUnitBuilding::IsOverrideFlagSet(OverrideStatus flag)
{
	return (m_uiOverrideFlags & flag) != 0;
}

unsigned char AUnitBuilding::GetOverrideFlags()
{
	return m_uiOverrideFlags;
}

// What drives and staff do with it: nothing, unless a kind of building overrides these

float AUnitBuilding::RespondToDrive(AUnit&, unsigned char&)
{
	return 0.0f;
}

void AUnitBuilding::SatisfiedDrive(unsigned char&)
{
}

void AUnitBuilding::AssignStaff(AUnitStaff*)
{
}

void AUnitBuilding::UnAssignStaff(AUnitStaff*)
{
}

AKinematicsObstructionArray* AUnitBuilding::GetKinematicsObstructionArray()
{
	return nullptr;
}

bool AUnitBuilding::HasPostCreatedGameState()
{
	AUnitComponent* component = GetComponent(AVisComponent::m_sClass);
	return component && component->HasPostCreatedGameState();
}

void AUnitBuilding::SwitchToPostCreatedGameState()
{
	GetComponent(AVisComponent::m_sClass)->RunPostCreatedGameState();
}

bool AUnitBuilding::MatchIsBuilding(AUnit* unit)
{
	return unit->IsBuilding();
}

bool AUnitBuilding::MatchIsNotBuilding(AUnit* unit)
{
	return !unit->IsBuilding();
}

// Accessors

AAccessorTable* AUnitBuilding::GetAccessorTable()
{
	return &sm_oAccessorTable;
}

AAccessorTable* AUnitBuilding::StaticGetAccessorTable()
{
	return &sm_oAccessorTable;
}

void AUnitBuilding::GetBuildingHeading(PPropertyValue& value)
{
	value.SetTLString(Imp_GetScreenName());
}

void AUnitBuilding::GetAestheticEffectMonthlyCost(PPropertyValue& value)
{
	value = m_pAestheticEffect ? m_pAestheticEffect->GetMonthlyCost() : 0.0f;
}

void AUnitBuilding::GetAestheticEffectActive(PPropertyValue& value)
{
	value = m_pAestheticEffect && m_pAestheticEffect->IsActive();
}

void AUnitBuilding::SetAestheticEffectActive(const PPropertyValue& value)
{
	if (!m_pAestheticEffect)
		return;
	const bool isActive = value.GetBoolean();
	m_pAestheticEffect->SetActive(isActive);
	for (ABuildingParticlesNode* node = m_oParticles.Begin(); node != m_oParticles.End(); node = node->Next())
		node->m_oParticles.SetAestheticEffectActive(isActive);
	ASoundManager::GetInstance()->PlayVoice(static_cast<ASoundManager::VOICE>(5),
	                                        static_cast<ASoundManager::VOICETYPE>(6));
}

void AUnitBuilding::JumpToLinkedBuilding(const PPropertyValue&)
{
	AUnitBuilding* linked = GetLinkedBuilding();
	if (!linked || linked == this)
		return;
	ARootState& state = jpog::GetRootStateController().GetCurrentGameState();
	if (!state.IsA(AFollowState::m_sClass))
		return;
	AFollowState& follow = static_cast<AFollowState&>(state);
	const AUnit* selected = follow.GetSelectedUnit();
	if (selected == this)
		follow.SetSelectedUnit(linked);
	else if (selected == linked)
		follow.SetSelectedUnit(this);
}
