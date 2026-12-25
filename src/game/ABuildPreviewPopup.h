#pragma once

#include "game/AGameDialog.h"

class AGUIRenderModel;

// What the build menu shows about the building that the player looks at (SimJP.exe): its model, a text, the cost and
// how many there are.
class ABuildPreviewPopup : public AGameDialog
{
public:
	ABuildPreviewPopup(); // the dialog "BuildingInfoPanel"
	explicit ABuildPreviewPopup(const char* name);
	~ABuildPreviewPopup() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool OnActivate() override;
	bool OnDeactivate() override;
	bool OnUpdate(float deltaTime) override;

	Toshi::TGUIWidget* GetNameLabel();
	Toshi::TGUIWidget* GetCostLabel();
	Toshi::TGUIWidget* GetCountLabel();
	Toshi::TGUIWidget* GetHelpLabel();
	Toshi::TGUIWidget* GetFootprint();
	AGUIRenderModel* GetPreviewRenderer();

private:
	void Initialise();

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TGUIWidget* m_pNameLabel = nullptr; // never set, and undefined in the original, as the footprint
	Toshi::TGUIWidget* m_pCostLabel = nullptr;
	Toshi::TGUIWidget* m_pCountLabel = nullptr;
	Toshi::TGUIWidget* m_pHelpLabel = nullptr;
	Toshi::TGUIWidget* m_pFootprint = nullptr;
	Toshi::TGUIWidget* m_pPreview = nullptr; // where the model goes
	AGUIRenderModel* m_pPreviewRenderer = nullptr;
};
