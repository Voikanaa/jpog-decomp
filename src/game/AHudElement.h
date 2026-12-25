#pragma once

#include "common/abi.h"
#include "game/AGUIGameHUD.h"
#include "toshi/gui/TGUIRectangle.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TNodeList.h"

namespace Toshi
{
class TCString;
class TGUIWidget;
} // namespace Toshi

// A part of the HUD, which AGUISystem has a list of (SimJP.exe). The names of this class's functions, and of
// AWidgetHudElement's, are ours, except for those that exported classes override.
class AHudElement : public Toshi::TObject, public Toshi::TNodeList<AHudElement>::TNode
{
public:
	AHudElement() = default;
	~AHudElement() override = default;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	virtual bool Init();
	virtual int GetWidth() const = 0;
	virtual int GetHeight() const = 0;
	virtual void GetPosition(int& x, int& y) const = 0;
	virtual void GetBBox(Toshi::TGUIRectangle& rectangle) const = 0;
	virtual void SetPosition(int x, int y) = 0;
	virtual void SetSize(int width, int height) = 0;
	// The element is on the screen while it is both visible and enabled.
	virtual void SetVisible(bool isVisible);
	virtual void SetEnabled(bool isEnabled); // whether the state has this part
	// The parts that the current state shows.
	virtual void SetHudVisibility(AGUIGameHUD::HUDComponents components);

	void Update(float deltaTime);
	bool IsVisible() const { return m_bVisible; }
	bool IsShown() const { return m_bVisible && m_bEnabled; }

protected:
	virtual void Imp_Update(float deltaTime);
	virtual void Imp_UpdateAesthetics(float deltaTime); // only while it is shown
	virtual void OnChangeVisibility(bool isShown) = 0;
	virtual void EnableInput(bool isEnabled) = 0;

private:
	bool m_bVisible = false;
	bool m_bEnabled = true;
};

// A part of the HUD that is a widget, such as a dialog of `main.gui`.
class AWidgetHudElement : public AHudElement
{
public:
	AWidgetHudElement() = default;
	~AWidgetHudElement() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	int GetWidth() const override;
	int GetHeight() const override;
	void GetPosition(int& x, int& y) const override;
	void GetBBox(Toshi::TGUIRectangle& rectangle) const override;
	void SetPosition(int x, int y) override;
	void SetSize(int width, int height) override;

	Toshi::TGUIWidget* GetWidget() const { return m_pWidget; }

protected:
	void OnChangeVisibility(bool isShown) override;
	void EnableInput(bool isEnabled) override;

	// Shows a copy of a dialog, invisible at first.
	void LoadWidget(const Toshi::TCString& name);
	// Puts the widget on the screen, if it isn't anywhere yet. The element deletes it if it is the owner.
	void SetWidget(Toshi::TGUIWidget* widget, bool isOwner);
	void ReleaseWidget();

	static int GetScreenWidth();
	static int GetScreenHeight();

private:
	bool m_bOwner = false;
	Toshi::TGUIWidget* m_pWidget = nullptr;
};
