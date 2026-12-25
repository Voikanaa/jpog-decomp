#pragma once

#include "game/AHudElement.h"
#include "game/AParkEventSystem.h"
#include "game/DeclareClass.h"
#include "toshi/gui/TGUIActionEvent.h"
#include "toshi/kernel/TEvent.h"

class PGUIButton;
class PGUIItemData;
class PGUIListBox;

namespace Toshi
{
class TGUITextureSection;
} // namespace Toshi

// The faces of those who sent messages, and a button with the number of new ones (SimJP.exe, not exported; our names).
class AParkEventHudElement : public AWidgetHudElement
{
public:
	AParkEventHudElement();
	~AParkEventHudElement() override;

	bool Init() override;
	void SetHudVisibility(AGUIGameHUD::HUDComponents components) override;
	void EnableInput(bool isEnabled) override { AWidgetHudElement::EnableInput(isEnabled); }

	void AddAllFolders();
	// The list is wide while the player reads the messages; else only as wide as its faces.
	void SetOpen(bool isOpen);
	void UpdateMessages();                                          // after messages came, went or were read
	PGUIListBox& GetList() { return *m_pList; }                     // of folders
	static AParkEventSystem::Folder* GetFolder(PGUIItemData* item); // null for null

	// What AGameController connects to AParkEventSystem.
	using FolderListener = Toshi::TListener<AParkEventHudElement, AParkEventSystem, AParkEventSystem::Folder>;
	using EventListener = Toshi::TListener<AParkEventHudElement, AParkEventSystem, AParkEvent>;
	static bool TSTDCALL OnFolderAdded(AParkEventHudElement* element, AParkEventSystem* system,
	                                   AParkEventSystem::Folder* folder);
	static bool TSTDCALL OnFolderRemoved(AParkEventHudElement* element, AParkEventSystem* system,
	                                     AParkEventSystem::Folder* folder);
	static bool TSTDCALL OnEventChange(AParkEventHudElement* element, AParkEventSystem* system, AParkEvent* event);
	FolderListener m_oFolderAddedListener;
	FolderListener m_oFolderRemovedListener;
	EventListener m_oEventRemovedListener;
	EventListener m_oEventAddedListener;

	JPOG_DECLARE_GAME_CLASS()

	PGUIItemData* CreateItem(AParkEventSystem::Folder& folder) const;
	static bool TSTDCALL OnMailButton(AParkEventHudElement* element, PGUIButton* button, Toshi::TGUIActionEvent* event);

	PGUIListBox* m_pList = nullptr;
	Toshi::TGUIWidget* m_pMessageCount = nullptr;
	Toshi::TGUIWidget* m_pMailIcon = nullptr;
	Toshi::TGUITextureSection* m_apFlags[AParkEventInfo::PRIORITY_COUNT] = {};
	Toshi::TGUITextureSection* m_apFaces[AParkEventInfo::SENDER_COUNT] = {};
	Toshi::TGUITextureSection* m_apBackings[AParkEventInfo::PRIORITY_COUNT] = {};
	Toshi::TListener<AParkEventHudElement, PGUIButton, Toshi::TGUIActionEvent> m_oMailListener;
	bool m_bOpen = false;
};
