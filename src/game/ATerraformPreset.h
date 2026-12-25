#pragma once

#include "common/layout.h"
#include "game/AScrollingState.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/math/TVector3.h"

// The player makes lakes, mountains and hills, or levels the ground (SimJP.exe): squares of three sizes.
class ATerraformPreset : public AScrollingState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	enum TERRAFORM_TYPE : int // our names
	{
		TERRAFORM_LAKE,
		TERRAFORM_MOUNTAIN,
		TERRAFORM_HILL,
		TERRAFORM_FLATTEN,
		TERRAFORM_COUNT
	};

	explicit ATerraformPreset(TERRAFORM_TYPE type);
	~ATerraformPreset() override;

	bool ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map) override;
	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;
	void Render() override;

private:
	static constexpr int NUM_SIZES = 3;

	// -1 where it can't be. The steps between the heights that are compared have the length `stepX` and `stepZ`.
	int GetCostForSection(float left, float top, float right, float bottom, float stepX, float stepZ, float height);
	void ClipSelection();
	void GetEndPoint();
	void TerraformSelection();
	bool CanTerraform(); // says why not
	bool PayForTerraForm();
	// Shows the units in the way; false if there are any.
	bool RecheckForUnits(bool isWarning);

	// Our names. The square around the target, or the selection between the start and the end.
	void SelectSquare();
	void UpdateMountainHeight();
	void ShowHint(int text);
	float GetSize() const { return m_afSizes[m_iSize]; }

	static const float s_mfLakeHeight;
	static const float s_mfHillHeight;
	static const float s_mfMountainHeight; // of the largest

	TERRAFORM_TYPE m_eType;
	bool m_bDragging = false; // from the start to the target; only without m_bPreset
	bool m_bFree = false;     // never set: the player would choose the height, and the selection would start anywhere
	float m_fHeight;
	float m_fMaxHeight = 0.0f; // for m_bFree
	float m_fMinHeight = 0.0f;
	Toshi::TVector3 m_vStart;
	Toshi::TVector3 m_vEnd;
	Toshi::TVector3 m_vTarget;
	bool m_bPreset = true; // squares only; always set
	int m_iSize = 0;
	float m_afSizes[NUM_SIZES];
	int m_iCost = 0;
	float m_fHintTime = -1.0f;
	Toshi::TObject* m_apObjects[4] = {}; // never set
	float m_fTimeSinceUnitCheck = 100.0f;
	float m_fUnitCheckPeriod = 0.4f;
};

JPOG_ASSERT_SIZE(ATerraformPreset, 0xCC);
