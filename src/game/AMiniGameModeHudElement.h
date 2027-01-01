#pragma once

#include "game/AGUICommands.h"
#include "game/AHudElement.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/TLocale.h"

namespace Toshi
{
class TGUITextureSection;
} // namespace Toshi

// What the ranger in the helicopter can do, each with its picture and key (SimJP.exe). They are all shown for some
// seconds, and then only the current one. Except for the class the names are ours.
class AMiniGameModeHudElement : public AWidgetHudElement
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AMiniGameModeHudElement();
	~AMiniGameModeHudElement() override;

	bool Init() override;
	void SetHudVisibility(AGUIGameHUD::HUDComponents components) override;

	void AddMode(int mode, const Toshi::TLString& name, Toshi::TGUITextureSection* icon, bool isEnabled,
	             AGUICommands::eSimJPCommandEnum command); // up to eight
	void SetModeEnabled(int mode, bool isEnabled);
	void SetCurrentMode(int mode);    // shows all if it is another one
	void ShowAllModes(float seconds); // less than 0 for the usual time
	void ShowCurrentMode();
	bool AreAllModesShown() const { return m_fTime > 0.0f; }

protected:
	void Imp_UpdateAesthetics(float deltaTime) override;

private:
	static constexpr int MAX_MODES = 8;

	struct Mode
	{
		int m_iMode = 0;
		bool m_bUsed = false;
		bool m_bEnabled = false;
		Toshi::TLString m_sName;
		Toshi::TGUITextureSection* m_pIcon = nullptr;
		AGUICommands::eSimJPCommandEnum m_eCommand = AGUICommands::COMMAND_NONE;
	};

	int FindMode(int mode) const; // -1 if there is none
	bool IsShown(int index) const;
	void SetHidden(Toshi::TGUIWidget& widget, bool isHidden);
	void ShowMode(Toshi::TGUIWidget& icon, Toshi::TGUIWidget& key, int index);
	void Refresh();

	bool m_bChanged = true;
	Toshi::TGUIWidget* m_pName = nullptr;
	Toshi::TGUIWidget* m_pAllPanel = nullptr;
	Toshi::TGUIWidget* m_pCurrentPanel = nullptr;
	Toshi::TGUIWidget* m_apIcons[MAX_MODES] = {};
	Toshi::TGUIWidget* m_apKeys[MAX_MODES] = {};
	Toshi::TGUIWidget* m_pCurrentKey = nullptr;
	Toshi::TGUIWidget* m_pCurrentIcon = nullptr;
	float m_fTime = 1.0f;
	int m_iCurrent = -1;
	int m_iCount = 0;
	Mode m_aModes[MAX_MODES];
};
