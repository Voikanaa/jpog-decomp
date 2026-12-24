#pragma once

#include "pguicore/PGUIPanel.h"

// A panel that the program paints (PGUICore.dll).
class PGUIOwnerDraw : public PGUIPanel
{
	PGUI_DECLARE_WIDGET(PGUIOwnerDraw)

public:
	class CallBack // the original has it inline only; the functions' names are ours
	{
	public:
		virtual void Pack(PGUIOwnerDraw* widget) = 0;
		virtual void Layout(PGUIOwnerDraw* widget) = 0;
		virtual void Paint(PGUIOwnerDraw* widget, Toshi::TGUIDisplayContext* context) = 0;

	protected:
		~CallBack() = default;
	};

	PGUIOwnerDraw* Clone() const override; // without the callback
	void Pack() override;
	void Layout(short width, short height) override;
	virtual void Paint(Toshi::TGUIDisplayContext* context);
	using TGUIWidget::Paint;

	CallBack* SetCallBack(CallBack* callback); // returns the one before
	CallBack* GetCallBack();

private:
	CallBack* m_pCallBack = nullptr;
};

JPOG_ASSERT_SIZE(PGUIOwnerDraw, 0x90);
