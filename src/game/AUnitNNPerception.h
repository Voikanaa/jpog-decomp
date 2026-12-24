#pragma once

#include "game/AUnitNNManager.h"

class ANeuralNetInterface;
class AUnit;

// What a unit sees in others, by the neural net of its type (SimJP.exe).
class AUnitNNPerception : public Toshi::TObject
{
public:
	AUnitNNPerception();
	AUnitNNPerception(const AUnitNNPerception&) = delete;
	AUnitNNPerception& operator=(const AUnitNNPerception&) = delete;
	~AUnitNNPerception() override;

	Toshi::TClass& GetClass() const override;

	bool Create(const Toshi::TCString& typeName, bool unused);
	void Learn(const AUnit& unit); // one step towards what the type should see in that kind of unit
	// The strongest output for the unit, after `scaledOutput` is multiplied by `scale`.
	NNPERCEPTION_OUTPUTS GetOutputType(const AUnit& unit, NNPERCEPTION_OUTPUTS scaledOutput, float scale);
	bool Save(); // does nothing and gives false
	bool AreInputsZero();
	const NNOutputs* GetOutputs(); // of the type, by kind; can be null
	const float* GetInputs();      // of the type; can be null

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	static const float cm_fOutputThreshold;
	static const int cm_iNNCacheSize;

	bool ComputeNNOutputs(const AUnit& unit, float* outputs); // false if it can't

	AUnitNNManager::AUnitNNNode* m_pNode;
	ANeuralNetInterface* m_pNet;
	unsigned int m_uiFlags; // 1: owns the net; never set
};

JPOG_ASSERT_SIZE(AUnitNNPerception, 0x10);
