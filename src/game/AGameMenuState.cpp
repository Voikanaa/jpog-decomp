#include "game/AGameMenuState.h"

#include "game/AArtifactPlacementState.h"
#include "game/ABuildPlacementState.h"
#include "game/ABuildPreviewPopup.h"
#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/AConstants.h"
#include "game/ADemolishState.h"
#include "game/ADinopediaState.h"
#include "game/AFeatureInfo.h"
#include "game/AFloraPlacementState.h"
#include "game/AGUIMenuItem.h"
#include "game/AGUIRenderModel.h"
#include "game/AHeadOfficeDialogState.h"
#include "game/ALocale.h"
#include "game/AParkInfo.h"
#include "game/AParkManager.h"
#include "game/AParkManagerDialogState.h"
#include "game/APathLayingState.h"
#include "game/APlayerInfo.h"
#include "game/ARoadAddonPlacementState.h"
#include "game/ASelectState.h"
#include "game/ATerraformPreset.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitInfoState.h"
#include "game/AUnitManager.h"
#include "game/AWallAddonPlacementState.h"
#include "game/AWallLayingState.h"
#include "game/AWallManager.h"
#include "game/AWeatherManager.h"
#include "game/ParkState.h"
#include "game/UnitLink.h"
#include "pguicore/PGUIDialog.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/strings/TWString.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TSceneObject.h"

using Toshi::TClass;
using Toshi::TGUIWidget;
using Toshi::TLString;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TSystem;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(AGameMenuState, AMenuState)

namespace
{

constexpr float STATUS_SECONDS = 5.0f; // between updates
constexpr float POPUP_SECONDS = 60.0f;
constexpr float VIEW_DEGREES = 45.0f;
constexpr auto HUD_MONEY = 1; // our name

constexpr int TEXT_NO_FENCES = 0x1464;
constexpr int TEXT_TOO_EXPENSIVE = 0x203A;
constexpr int TEXT_TOO_MANY = 0x203C;

constexpr unsigned int DEMOLISH_ALL = 0xF;
constexpr int LURE_HERBIVORES = 0; // of AArtifactPlacementState
constexpr int LURE_CARNIVORES = 1;

TPCString Name(const char* name)
{
	return TSystem::GetCStringPool()->Get(name);
}

bool IsCommand(const TPCString& command, const char* name)
{
	return command == Name(name);
}

const char* GetText(const TPCString& string)
{
	return string.GetCString().GetString(0);
}

void SetItemState(AGUIMenuItem& item, unsigned int state, bool isOn)
{
	item.SetState(state, isOn);
}

bool HasUnit(const char* type)
{
	AUnitManager& units = *AUnitManager::GetUnitManager();
	Toshi::TNodeList<AUnit>::Iterator first = units.GetUnitList().Begin();
	return units.FindUnitOfType(units.GetUnitType(Name(type)), first) != nullptr;
}

// The one that is closest to the camera, or null.
AUnit* FindClosestUnit(const char* type)
{
	const AUnitManager& units = *AUnitManager::GetUnitManager();
	const TVector3& position = ACameraManager::GetCameraManager()->GetActiveCamera()->GetPosition();
	return units.FindClosestUnitOfType(AUnitManager::GetUnitManager()->GetUnitType(Name(type)), position);
}

} // namespace

AGameMenuState::AGameMenuState()
    : AMenuState(AGUISystem::MENU_PARK_MANAGER),
      m_pPreview(static_cast<ABuildPreviewPopup*>(
          AGUISystem::GetGUISystem()->GetCachedGameDialog(&ABuildPreviewPopup::m_sClass)))
{
}

AGameMenuState::AGameMenuState(const TPCString& menu)
    : AMenuState(menu), m_pPreview(static_cast<ABuildPreviewPopup*>(
                            AGUISystem::GetGUISystem()->GetCachedGameDialog(&ABuildPreviewPopup::m_sClass)))
{
}

AGameMenuState::~AGameMenuState() = default;

bool AGameMenuState::OnUpdate(float deltaTime)
{
	if (!m_bIsOpen)
	{
		RemoveSelf();
		return true;
	}
	m_fStatusTime += deltaTime;
	if (m_fStatusTime > STATUS_SECONDS)
	{
		m_fStatusTime = 0.0f;
		if (IsPreviewTypeItem(m_pSelectedItem))
			UpdateStatus(m_pSelectedItem);
	}
	return true;
}

// Only shows what the player can do now.
void AGameMenuState::OnInsertion()
{
	AMenuState::OnInsertion();
	GetHUDState().SetHUD(static_cast<AGUIGameHUD::HUDComponents>(GetHUDState().GetHUD() | HUD_MONEY));

	AGUIMenuItem* gotoEntrance = m_pItem->FindChildItem(Name("GotoParkEntrance"), false);
	AGUIMenuItem* buildEntrance = m_pItem->FindChildItem(Name("BuildParkEntrance"), false);
	if (gotoEntrance && buildEntrance)
	{
		const bool hasEntrance = AParkManager::GetParkInfo()->GetNumParkEntrances() != 0;
		SetItemState(*gotoEntrance, TGUIWidget::STATE_VISIBLE, hasEntrance);
		SetItemState(*buildEntrance, TGUIWidget::STATE_VISIBLE, !hasEntrance);
	}

	AGUIMenuItem* emergencyOn = m_pItem->FindChildItem(Name("EmergencyOn"), false);
	AGUIMenuItem* emergencyOff = m_pItem->FindChildItem(Name("EmergencyOff"), false);
	if (emergencyOn && emergencyOff)
	{
		AParkManager& park = *AParkManager::GetParkManager();
		const bool isEmergency = park.IsEmergencyMode();
		const bool isPossible = park.GetParkState() != park.GetToggleParkEmergencyState();
		SetItemState(*emergencyOff, TGUIWidget::STATE_VISIBLE, isEmergency);
		SetItemState(*emergencyOn, TGUIWidget::STATE_VISIBLE, !isEmergency);
		SetItemState(*emergencyOff, TGUIWidget::STATE_ENABLED, isPossible);
		SetItemState(*emergencyOn, TGUIWidget::STATE_ENABLED, isPossible);
	}

	// Bug of the original: the safaris depend on the helicopters' feature, not on their own.
	const TPCString feature = Name("GotoChopper");
	if (AGUIMenuItem* gotoHelicopter = m_pItem->FindChildItem(feature, false))
		SetItemState(*gotoHelicopter, TGUIWidget::STATE_ENABLED,
		             HasUnit("rgrcopt") && jpog::GetFeatureInfo().IsFeatureAvailable(feature));
	if (AGUIMenuItem* gotoSafari = m_pItem->FindChildItem(Name("GotoSafari"), false))
		SetItemState(*gotoSafari, TGUIWidget::STATE_ENABLED,
		             HasUnit("jeep") && jpog::GetFeatureInfo().IsFeatureAvailable(feature));
}

void AGameMenuState::OnActivate()
{
	AMenuState::OnActivate();
	PGUIDialog* dialog = m_pPreview->GetGUIDialog();
	AGUISystem::GetGUISystem()->AddDialog(dialog);
	dialog->SetState(TGUIWidget::STATE_VISIBLE, 0u);
}

void AGameMenuState::OnDeactivate()
{
	GetHUDState().SetHintMessage(TLString(), 0.0f);
	AGUISystem::GetGUISystem()->RemoveDialog(m_pPreview->GetGUIDialog());
	AMenuState::OnDeactivate();
}

// A building that the player can't have now keeps the menu open.
bool AGameMenuState::DoMenuPreCommand(AGUIMenuItem*)
{
	return !m_pPreview->GetGUIDialog()->IsState(TGUIWidget::STATE_VISIBLE) || m_bCanBuild;
}

// Most states take the menu's place; dialogs come on top of it.
void AGameMenuState::DoMenuCommand(AGUIMenuItem* item)
{
	const TPCString command = item->GetCommand();
	const char* const name = GetText(command);
	ARootState& parent = *GetParent();

	if (IsCommand(command, "Dinopedia"))
		return TransferControl(new ADinopediaState());
	if (IsCommand(command, "EmergencyOn") || IsCommand(command, "EmergencyOff"))
	{
		ToggleEmergencyMode();
		return;
	}
	if (IsCommand(command, "GotoParkEntrance"))
	{
		if (const AUnit* entrance = FindClosestUnit("welccntr"))
			return parent.TransferControl(new AUnitInfoState(jpog::GetUnitProxy(*entrance)));
		return RemoveSelf();
	}
	if (IsCommand(command, "GotoChopper") || IsCommand(command, "GotoSafari"))
	{
		if (const AUnit* unit = FindClosestUnit(IsCommand(command, "GotoChopper") ? "rgrcopt" : "jeep"))
			return parent.TransferControl(new ASelectState(jpog::GetUnitProxy(*unit)));
		return RemoveSelf();
	}
	if (IsCommand(command, "BuildParkEntrance"))
		return parent.TransferControl(new ABuildPlacementState("welccntr"));
	if (IsCommand(command, "road"))
		return parent.TransferControl(new APathLayingState(nullptr));
	if (IsCommand(command, "bin") || IsCommand(command, "bench"))
		return parent.TransferControl(new ARoadAddonPlacementState(name));

	AWallManager& walls = *AParkManager::GetWallManager();
	const AWallManager::WALLADDON_TYPE addon = walls.GetWallAddonType(command);
	if (addon != AWallManager::WALLADDON_NONE)
		return parent.TransferControl(new AWallAddonPlacementState(addon, name));
	const AWallManager::WALLSIZE size = walls.GetWallSectionSize(command);
	if (size != AWallManager::WALLSIZE_NONE)
		return parent.TransferControl(new AWallLayingState(size, nullptr));

	if (IsCommand(command, "lurecrn"))
		return parent.TransferControl(new AArtifactPlacementState(LURE_CARNIVORES));
	if (IsCommand(command, "lurehrb"))
		return parent.TransferControl(new AArtifactPlacementState(LURE_HERBIVORES));
	if (item->GetType() == AGUIMenuItem::ITEM_UNIT)
		return parent.TransferControl(new ABuildPlacementState(name));
	if (IsCommand(command, "Lake"))
		return parent.TransferControl(new ATerraformPreset(ATerraformPreset::TERRAFORM_LAKE));
	if (IsCommand(command, "Mountain"))
		return parent.TransferControl(new ATerraformPreset(ATerraformPreset::TERRAFORM_MOUNTAIN));
	if (IsCommand(command, "Hill"))
		return parent.TransferControl(new ATerraformPreset(ATerraformPreset::TERRAFORM_HILL));
	if (IsCommand(command, "Flatten"))
		return parent.TransferControl(new ATerraformPreset(ATerraformPreset::TERRAFORM_FLATTEN));
	if (IsCommand(command, "Freeform")) // was never finished
		return;
	if (IsCommand(command, "ModernFlora"))
		return parent.TransferControl(new AFloraPlacementState(false));
	if (IsCommand(command, "PaleoFlora"))
		return parent.TransferControl(new AFloraPlacementState(true));
	if (IsCommand(command, "Demolish"))
		return parent.TransferControl(new ADemolishState(DEMOLISH_ALL, true));
	if (IsCommand(command, "AHeadOfficeObjectivesDialog"))
		return TransferControl(new AHeadOfficeDialogState("AHeadOfficeObjectivesDialog"));
	if (item->GetType() == AGUIMenuItem::ITEM_DIALOG)
		return TransferControl(new AParkManagerDialogState(name));
	RemoveSelf();
}

void AGameMenuState::DoMenuChange(AGUIMenuItem* item)
{
	PGUIDialog* dialog = m_pPreview->GetGUIDialog();
	if (!IsPreviewTypeItem(item))
	{
		dialog->SetState(TGUIWidget::STATE_VISIBLE, 0u);
		return;
	}
	PositionInfoPanel(dialog);
	dialog->Layout(-1, -1);
	dialog->Pack();
	dialog->SetState(TGUIWidget::STATE_VISIBLE, TGUIWidget::STATE_VISIBLE);
	AGUIRenderModel& preview = *m_pPreview->GetPreviewRenderer();
	preview.Clear();
	AUnitFactoryUnitType* type = AUnitManager::GetUnitManager()->GetUnitType(item->GetCommand());
	if (type->GetSubSection("PreviewScene"))
	{
		preview.Load(type);
	}
	else
	{
		TPCString model;
		type->GetUnitAttribute(model, Name("Model"), Name("Animations"));
		TVector3 position(0.0f, 0.0f, 0.0f);
		type->GetUnitAttribute(position.y, Name("CenterHeight"), Name("Traits"));
		Toshi::TQuaternion rotation = Toshi::TQuaternion::IDENTITY;
		rotation.RotateAroundAxis(TVector3::VEC_POSX, Toshi::TMath::HALF_PI);
		AAnimatableObject* object = preview.InsertAnimatable(GetText(model), position, rotation, nullptr, nullptr);
		float radius = 0.0f; // undefined in the original if the type has none; nothing uses it
		type->GetUnitAttribute(radius, Name("CamRadius"), Name("Traits"));
		preview.SetViewRadius(radius);
		preview.SetViewAngle(Toshi::TMath::PI / 180.0f * VIEW_DEGREES);
		int flags = 0;
		if (type->GetUnitAttribute(flags, Name("UnitFlags"), Name("Flags")) && (flags & AUnit::FLAG_BUILDING))
			preview.AddTreesToPreview(object);
	}
	UpdateStatus(item);
}

AMenuState::MenuPosition AGameMenuState::GetMenuPosition()
{
	return POSITION_BOTTOM_LEFT;
}

bool TSTDCALL AGameMenuState::OnEmergencyModeResponse(AGameMenuState* state, AMessagePopupState*,
                                                      AMessagePopupState::ResponseEvent* event)
{
	if (event->m_eCommand == AGUICommands::COMMAND_YES)
		AParkManager::GetParkManager()->ToggleParkEmergencyMode();
	state->RemoveSelf();
	return false;
}

bool AGameMenuState::ToggleEmergencyMode()
{
	TLString heading;
	TLString message;
	TLString action;
	const bool isPossible = AParkManager::GetParkManager()->GetToggleParkEmergencyInfo(heading, message, action);
	auto* popup = new AMessagePopupState(heading, message, !isPossible,
	                                     isPossible ? AGUICommands::COMMAND_YES : AGUICommands::COMMAND_NONE,
	                                     isPossible ? AGUICommands::COMMAND_NO : AGUICommands::COMMAND_BACK,
	                                     AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE, false, POPUP_SECONDS);
	if (isPossible)
		m_oEmergencyListener.Connect(&popup->GetResponseEmitter(), this, OnEmergencyModeResponse, 0);
	TransferControl(popup);
	return true;
}

void AGameMenuState::UpdateStatus(AGUIMenuItem* item)
{
	Toshi::TLocale* locale = TSystem::GetLocale();
	const TPCString command = item->GetCommand();
	AUnitFactoryUnitType* type = AUnitManager::GetUnitManager()->GetUnitType(command);
	if (!type)
		return;
	int cost = 0;
	if (TSystem::StringCompare(GetText(type->GetTypeName()), "road", -1) == 0)
		cost = AConstants::GetIntConstant(AConstantTypes::PathCost);
	else
		type->GetUnitAttribute(cost, Name("BuildCost"), Name("Traits"));
	TLString help;
	type->GetUnitAttribute(help, Name("Help"), Name("Unit"));
	ALocale::FormatMoney(cost, m_pPreview->GetCostLabel()->GetParameter(0).GetTLString().GetVolatileString());
	m_pPreview->GetHelpLabel()->SetParameter(0, help);

	m_bCanBuild = true;
	Toshi::TWString countText;
	TLString reason;
	AWallManager& walls = *AParkManager::GetWallManager();
	if (!AParkManager::GetParkInfo()->CanBuildType(command.GetCString(), reason))
	{
		m_bCanBuild = false;
	}
	else
	{
		if (cost > AParkManager::GetPlayerInfo()->GetPlayerMoney())
		{
			reason = locale->Get(TEXT_TOO_EXPENSIVE);
			m_bCanBuild = false;
		}
		const bool isFence = walls.GetWallSectionSize(command) != AWallManager::WALLSIZE_NONE;
		const int count = isFence ? walls.GetWallCount() : static_cast<int>(type->GetNumUnits());
		const int allowed = isFence ? walls.GetNumWallsAllowed() : type->GetNumUnitsAllowed();
		if (allowed > 0)
		{
			countText.Format(Toshi::TWString("%i/%i").GetString(0), count, allowed);
			if (count >= allowed)
			{
				reason = locale->Get(TEXT_TOO_MANY);
				m_bCanBuild = false;
			}
		}
	}
	if (walls.GetWallAddonType(command) != AWallManager::WALLADDON_NONE && walls.GetWallCount() == 0)
	{
		reason = locale->Get(TEXT_NO_FENCES);
		m_bCanBuild = false;
	}
	m_pPreview->GetCountLabel()->GetParameter(0).GetTLString().GetVolatileString() = countText;
	GetHUDState().SetHintMessage(reason, 0.0f);

	// The model is red if the player can't build it.
	Toshi::TLightingNode* light = m_pPreview->GetPreviewRenderer()->GetLight(0);
	if (!m_bCanBuild)
	{
		light->SetAmbientColour(1.0f, 0.0f, 0.0f);
		return;
	}
	TVector3 ambient;
	AParkManager::GetWeatherManager()->GetLightAmbientStructures(AWeatherManager::WEATHER_NORMAL, ambient);
	light->SetAmbientColour(ambient.x, ambient.y, ambient.z);
}

// A building or a fence, that is, and not another menu.
bool AGameMenuState::IsPreviewTypeItem(AGUIMenuItem* item)
{
	return item && item->GetChildren().IsEmpty() && item->GetType() == AGUIMenuItem::ITEM_UNIT &&
	       (item->GetState() & TGUIWidget::STATE_ENABLED) != 0;
}
