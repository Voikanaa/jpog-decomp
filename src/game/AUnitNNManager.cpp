#include "game/AUnitNNManager.h"

#include "game/ANeuralNet.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <memory>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AUnitNNManager, TObject)

namespace
{

constexpr const char* s_aInputNames[AUnitNNManager::INPUT_COUNT] = {
    "PInput_Organic", "PInput_Repellent", "PInput_Meat",     "PInput_Carnivore", "PInput_Herbivore",
    "PInput_Aquatic", "PInput_Plant",     "PInput_MaxSpeed", "PInput_Size",      "PInput_Offensive"};

constexpr const char* s_aKindNames[AUnitNNManager::KIND_COUNT] = {
    "POutput_Large_Carnivore_",  "POutput_Medium_Carnivore_", "POutput_Small_Carnivore_", "POutput_Large_Herbivore_",
    "POutput_Medium_Herbivore_", "POutput_Small_Herbivore_",  "POutput_Human_",           "POutput_Plant_",
    "POutput_Vehicle_",          "POutput_Repellent_Object_"};

constexpr const char* s_aOutputNames[NNOutputs::COUNT] = {"Food", "Drink", "Social", "Threat", "Competitor"};

} // namespace

AUnitNNManager::AUnitNNNode::~AUnitNNNode()
{
	delete m_pNet;
	delete m_pFile;
	delete[] m_pfInputs;
	delete[] m_pOutputs;
}

AUnitNNManager::AUnitNNManager()
{
}

AUnitNNManager::~AUnitNNManager() = default;

void AUnitNNManager::Create()
{
}

AUnitNNManager::AUnitNNNode* AUnitNNManager::GetUnitNNNode(const TCString& name)
{
	for (AUnitNNNode* node = m_oNodes.Begin(); node != m_oNodes.End(); node = node->Next())
		if (node->m_sName.Compare(name.GetString(0), -1) == 0)
			return node;
	return nullptr;
}

AUnitNNManager::AUnitNNNode* AUnitNNManager::CreateUnitNNNode(const TCString& name, bool withNet, bool)
{
	AUnitNNNode* node = GetUnitNNNode(name);
	if (!node)
	{
		node = new AUnitNNNode;
		node->m_sName = name.GetString(0);
		if (LoadUnitInput(*node))
			LoadUnitOutput(*node);
		m_oNodes.InsertTail(node);
	}
	if (withNet && node->m_pOutputs && !node->m_pNet)
		node->m_pNet = CreateNet(*node);
	return node;
}

ANeuralNetInterface* AUnitNNManager::CreateNet(AUnitNNNode& node)
{
	static constexpr int s_aHiddenLayerSizes[] = {7, 7};
	auto* net = new ANeuralNetInterface;
	if (LoadNetFile(node))
		net->LoadNet(*node.m_pFile);
	else
		net->CreateNet(INPUT_COUNT, NNOutputs::COUNT, 2, s_aHiddenLayerSizes);
	return net;
}

bool AUnitNNManager::LoadUnitInput(AUnitNNNode& node)
{
	AUnitFactoryUnitType* type = AUnitManager::GetUnitManager()->GetUnitType(node.m_sName.GetString(0));
	auto inputs = std::make_unique<float[]>(INPUT_COUNT);
	node.m_bAreInputsZero = true;
	for (int i = 0; i < INPUT_COUNT; ++i)
		if (!type->GetUnitAttribute(inputs[i], s_aInputNames[i], "PerceptionInputs"))
			return false;
	node.m_pfInputs = inputs.release();
	node.m_bAreInputsZero =
	    std::none_of(node.m_pfInputs, node.m_pfInputs + INPUT_COUNT, [](float input) { return input > 0.01f; });
	return true;
}

bool AUnitNNManager::LoadUnitOutput(AUnitNNNode& node)
{
	AUnitFactoryUnitType* type = AUnitManager::GetUnitManager()->GetUnitType(node.m_sName.GetString(0));
	auto outputs = std::make_unique<NNOutputs[]>(KIND_COUNT);
	for (int kind = 0; kind < KIND_COUNT; ++kind)
	{
		for (int i = 0; i < NNOutputs::COUNT; ++i)
		{
			TCString name;
			name.Format("%s%s", s_aKindNames[kind], s_aOutputNames[i]);
			if (!type->GetUnitAttribute(outputs[kind].m_afValues[i], name.GetString(0), "PerceptionOutputs"))
				return false;
		}
	}
	node.m_pOutputs = outputs.release();
	return true;
}

bool AUnitNNManager::LoadNetFile(AUnitNNNode& node)
{
	if (node.m_pFile)
		return true;
	TCString path;
	path.Format("%s%s.nwt", "Data/Units/", node.m_sName.GetString(0));
	auto file = std::make_unique<ANeuralNetFile>();
	if (!file->Read(path.GetString(0)))
		return false;
	node.m_pFile = file.release();
	return true;
}
