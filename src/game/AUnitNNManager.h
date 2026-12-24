#pragma once

#include "common/layout.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/strings/TCString.h"

class ANeuralNetFile;
class ANeuralNetInterface;
class AUnitFactoryUnitType;

// What a unit sees in another one, by the outputs of its net.
enum NNPERCEPTION_OUTPUTS : int
{
	NNPERCEPTION_FOOD, // our names, after the unit files
	NNPERCEPTION_DRINK,
	NNPERCEPTION_SOCIAL,
	NNPERCEPTION_THREAT,
	NNPERCEPTION_COMPETITOR,
	NNPERCEPTION_NONE
};

// How much of each a unit sees in the others of one kind.
struct NNOutputs
{
	static constexpr int COUNT = 5; // our name

	float m_afValues[COUNT]; // our name
};

JPOG_ASSERT_SIZE(NNOutputs, 0x14);

namespace jpog
{

// What a type of unit sees in another one.
struct PerceivedType : public Toshi::TNodeList<PerceivedType>::TNode
{
	const AUnitFactoryUnitType* type;
	int unused;
	NNOutputs outputs;
};

} // namespace jpog

// The neural nets of the types of units (SimJP.exe): how units look to others, and what they see in them.
class AUnitNNManager : public Toshi::TObject
{
public:
	static constexpr int INPUT_COUNT = 10; // our names
	static constexpr int KIND_COUNT = 10;

	// One type of unit. The arrays are null if its file has no such values.
	class AUnitNNNode : public Toshi::TNodeList<AUnitNNNode>::TNode
	{
	public:
		AUnitNNNode() = default;
		~AUnitNNNode();
		AUnitNNNode(const AUnitNNNode&) = delete;
		AUnitNNNode& operator=(const AUnitNNNode&) = delete;

		Toshi::TCString m_sName; // our names
		ANeuralNetInterface* m_pNet = nullptr;
		ANeuralNetFile* m_pFile = nullptr;
		float* m_pfInputs = nullptr;     // INPUT_COUNT, how it looks to others
		NNOutputs* m_pOutputs = nullptr; // KIND_COUNT, what it sees in each kind; its net learns these
		bool m_bAreInputsZero = false;   // others don't see it
		Toshi::TNodeList<jpog::PerceivedType> m_oPerceived; // the last results, newest first
	};

	AUnitNNManager();
	AUnitNNManager(const AUnitNNManager&) = delete;
	AUnitNNManager& operator=(const AUnitNNManager&) = delete;
	~AUnitNNManager() override;

	Toshi::TClass& GetClass() const override;

	void Create();
	AUnitNNNode* GetUnitNNNode(const Toshi::TCString& name); // null if there is none
	// Gives the existing one if there is one. Its net is only made if it is wanted and the type sees others.
	AUnitNNNode* CreateUnitNNNode(const Toshi::TCString& name, bool withNet, bool unused);
	ANeuralNetInterface* CreateNet(AUnitNNNode& node); // from its file, or a new one

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	// These read the unit's file and give whether it has all values.
	bool LoadUnitInput(AUnitNNNode& node);
	bool LoadUnitOutput(AUnitNNNode& node);
	bool LoadNetFile(AUnitNNNode& node);

	Toshi::TNodeList<AUnitNNNode> m_oNodes;
};

JPOG_ASSERT_SIZE(AUnitNNManager::AUnitNNNode, 0x38);
JPOG_ASSERT_SIZE(AUnitNNManager, 0x14);
