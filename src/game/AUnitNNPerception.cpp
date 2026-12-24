#include "game/AUnitNNPerception.h"

#include "game/ANeuralNet.h"
#include "game/AUnit.h"
#include "game/AUnitManager.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <iterator>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AUnitNNPerception, TObject)

const float AUnitNNPerception::cm_fOutputThreshold = 0.05f;
const int AUnitNNPerception::cm_iNNCacheSize = 10;

namespace
{

constexpr unsigned int FLAG_OWNS_NET = 1;

struct Range
{
	int input;
	float min;
	float max;
};

// The inputs, in the order of the unit files.
enum
{
	REPELLENT = 1,
	CARNIVORE = 3,
	HERBIVORE,
	PLANT = 6,
	SIZE = 8,
	OFFENSIVE
};

// What the inputs of a kind of unit are like. The kinds are in the order of AUnitNNNode::m_pOutputs; a unit is of the
// first one that fits.
struct Kind
{
	int rangeCount;
	Range ranges[7];
};

constexpr Kind s_aKinds[AUnitNNManager::KIND_COUNT] = {
    {2, {{CARNIVORE, 0.6f, 1.0f}, {SIZE, 0.7f, 1.0f}}},
    {2, {{CARNIVORE, 0.6f, 1.0f}, {SIZE, 0.4f, 0.7f}}},
    {2, {{CARNIVORE, 0.6f, 1.0f}, {SIZE, 0.1f, 0.4f}}},
    {2, {{HERBIVORE, 0.6f, 1.0f}, {SIZE, 0.7f, 1.0f}}},
    {2, {{HERBIVORE, 0.6f, 1.0f}, {SIZE, 0.4f, 0.7f}}},
    {2, {{HERBIVORE, 0.6f, 1.0f}, {SIZE, 0.1f, 0.4f}}},
    {3, {{CARNIVORE, 0.6f, 1.0f}, {HERBIVORE, 0.6f, 1.0f}, {SIZE, 0.0f, 0.1f}}},
    {1, {{PLANT, 0.3f, 1.0f}}},
    {7,
     {{0, 0.0f, 0.0f},
      {2, 0.0f, 0.0f},
      {CARNIVORE, 0.0f, 0.0f},
      {HERBIVORE, 0.0f, 0.0f},
      {PLANT, 0.0f, 0.0f},
      {SIZE, 0.5f, 1.0f},
      {OFFENSIVE, 0.5f, 1.0f}}},
    {2, {{0, 0.0f, 0.0f}, {REPELLENT, 0.5f, 1.0f}}},
};

bool Fits(const Kind& kind, const float* inputs)
{
	return std::none_of(kind.ranges, kind.ranges + kind.rangeCount, [inputs](const Range& range)
	                    { return inputs[range.input] < range.min || range.max < inputs[range.input]; });
}

} // namespace

AUnitNNPerception::AUnitNNPerception() : m_pNode(nullptr), m_pNet(nullptr), m_uiFlags(0)
{
}

AUnitNNPerception::~AUnitNNPerception()
{
	if (m_uiFlags & FLAG_OWNS_NET)
		delete m_pNet;
}

bool AUnitNNPerception::Create(const TCString& typeName, bool unused)
{
	m_pNode = AUnitManager::GetUnitManager()->GetNNetManager()->CreateUnitNNNode(typeName, true, unused);
	m_pNet = m_pNode->m_pNet;
	return true;
}

void AUnitNNPerception::Learn(const AUnit& unit)
{
	if (!m_pNet || !m_pNode->m_pOutputs)
		return;
	const float* unitInputs = unit.GetNNPerception()->GetInputs();
	if (!m_pNode->m_pfInputs || !unitInputs)
		return;
	float* inputs = m_pNet->GetInputArray();
	float* outputs = m_pNet->GetOutputArray();
	std::copy_n(unitInputs, AUnitNNManager::INPUT_COUNT, inputs);
	const Kind* kind = std::find_if(std::begin(s_aKinds), std::end(s_aKinds),
	                                [inputs](const Kind& candidate) { return Fits(candidate, inputs); });
	if (kind == std::end(s_aKinds))
		return;
	std::copy_n(m_pNode->m_pOutputs[kind - s_aKinds].m_afValues, NNOutputs::COUNT, outputs);
	m_pNet->LearnIteration();
}

NNPERCEPTION_OUTPUTS AUnitNNPerception::GetOutputType(const AUnit& unit, NNPERCEPTION_OUTPUTS scaledOutput, float scale)
{
	Toshi::TNodeList<jpog::PerceivedType>& perceived = m_pNode->m_oPerceived;
	jpog::PerceivedType* result = perceived.Begin();
	while (result != perceived.End() && result->type != unit.GetTypeInfo())
		result = result->Next();
	if (result == perceived.End())
	{
		if (perceived.Count() < cm_iNNCacheSize)
		{
			result = new jpog::PerceivedType;
		}
		else
		{
			result = perceived.Last();
			perceived.Remove(result);
		}
		perceived.InsertHead(result);
		result->type = unit.GetTypeInfo();
		if (!ComputeNNOutputs(unit, result->outputs.m_afValues))
			result->outputs = {};
	}

	NNOutputs outputs = result->outputs;
	outputs.m_afValues[scaledOutput] *= scale;
	int strongest = NNPERCEPTION_NONE;
	for (int i = 0; i < NNOutputs::COUNT; ++i)
	{
		const float output = outputs.m_afValues[i];
		if (output > cm_fOutputThreshold && (strongest == NNPERCEPTION_NONE || output > outputs.m_afValues[strongest]))
			strongest = i;
	}
	return static_cast<NNPERCEPTION_OUTPUTS>(strongest);
}

bool AUnitNNPerception::Save()
{
	return false;
}

bool AUnitNNPerception::AreInputsZero()
{
	return m_pNode->m_bAreInputsZero;
}

const NNOutputs* AUnitNNPerception::GetOutputs()
{
	return m_pNode->m_pOutputs;
}

const float* AUnitNNPerception::GetInputs()
{
	return m_pNode->m_pfInputs;
}

bool AUnitNNPerception::ComputeNNOutputs(const AUnit& unit, float* outputs)
{
	AUnitNNPerception& other = *unit.GetNNPerception();
	if (other.AreInputsZero() || !m_pNet)
		return false;
	const float* inputs = other.GetInputs();
	if (!m_pNode->m_pfInputs || !inputs)
		return false;
	std::copy_n(inputs, AUnitNNManager::INPUT_COUNT, m_pNet->GetInputArray());
	m_pNet->Compute(outputs);
	return true;
}
