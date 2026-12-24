#include "game/ANeuralNet.h"

#include "game/PrivateProfile.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/DefineClass.h"

#include <cmath>
#include <cstdarg>
#include <cstdlib>
#include <string>
#include <vector>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AAxon, TObject)
JPOG_DEFINE_CLASS(ASoma, TObject)
JPOG_DEFINE_CLASS(ANeuralNetFile, TObject)
JPOG_DEFINE_CLASS(ANeuralNet, TObject)
JPOG_DEFINE_CLASS(ANeuralNetInterface, TObject)

// Every axon is in two lists, those of its source and of its target; both delete it.
struct jpog::AxonNode : Toshi::TNodeList<AxonNode>::TNode
{
	explicit AxonNode(AAxon* newAxon) : axon(newAxon) {}
	~AxonNode() { delete axon; }
	AxonNode(const AxonNode&) = delete;
	AxonNode& operator=(const AxonNode&) = delete;

	AAxon* axon;
};

struct jpog::SomaNode : Toshi::TNodeList<SomaNode>::TNode
{
	explicit SomaNode(float activation) { soma.Create(activation); }

	ASoma soma;
};

struct jpog::SomaLayer : Toshi::TNodeList<SomaLayer>::TNode
{
	Toshi::TNodeList<SomaNode> somas;
};

namespace
{

using jpog::AxonNode;
using jpog::SomaLayer;
using jpog::SomaNode;
using Layers = Toshi::TNodeList<SomaLayer>;

constexpr int MIN_LAYERS = 3;
constexpr unsigned int CREATE = 10;
const char* const SECTION = "NeuralNet";

// The first soma that has inputs.
SomaNode* AfterBias(const Layers& layers, const SomaLayer& layer)
{
	SomaNode* first = layer.somas.Begin();
	return &layer == layers.Last() ? first : first->Next();
}

void ComputeActivations(const Layers& layers, const float* inputs, float (*activation)(float))
{
	const SomaLayer* inputLayer = layers.Begin();
	for (SomaNode* node = inputLayer->somas.Begin()->Next(); node != inputLayer->somas.End(); node = node->Next())
		node->soma.SetActivation(*inputs++);
	for (SomaLayer* layer = layers.Begin()->Next(); layer != layers.End(); layer = layer->Next())
	{
		for (SomaNode* node = AfterBias(layers, *layer); node != layer->somas.End(); node = node->Next())
			node->soma.SetActivation(activation(node->soma.ComputeActivationSum()));
	}
}

// 1 / (1 + e^-value). The original's exponential isn't rounded to a float before the sum.
float ComputeSigmoid(float value)
{
	return 1.0f / static_cast<float>(std::exp(static_cast<double>(-value)) + 1.0);
}

int CountWeights(const int* layerSizes, int layerCount)
{
	int count = 0;
	for (int i = 0; i + 1 < layerCount; ++i)
		count += (layerSizes[i] + 1) * layerSizes[i + 1];
	return count;
}

std::string Read(const std::string& key, const char* defaultValue, const char* fileName)
{
	char value[256];
	HGetPrivateProfileString(SECTION, key.c_str(), defaultValue, value, sizeof(value), fileName);
	return value;
}

int ReadInteger(const std::string& key, const char* defaultValue, const char* fileName)
{
	return static_cast<int>(std::strtol(Read(key, defaultValue, fileName).c_str(), nullptr, 10));
}

} // namespace

// AAxon

// The original leaves the weight and its last change to Create.
AAxon::AAxon() : m_fWeight(0.0f), m_fLastChange(0.0f), m_pSource(nullptr), m_pTarget(nullptr)
{
}

AAxon::~AAxon() = default;

void AAxon::Create(ASoma* source, ASoma* target)
{
	m_pSource = source;
	m_pTarget = target;
	Init(0.1f);
}

void AAxon::Init(float range)
{
	Toshi::TRandom random;
	const float value = random.GetFloat();
	m_fWeight = (value + value - 1.0f) * range;
	m_fLastChange = 0.0f;
}

ASoma* AAxon::Source()
{
	return m_pSource;
}

ASoma* AAxon::Target()
{
	return m_pTarget;
}

float AAxon::GetWeight()
{
	return m_fWeight;
}

float AAxon::SetWeight(float weight)
{
	const float old = m_fWeight;
	if (m_pSource != nullptr)
		m_fWeight = weight;
	return old;
}

float AAxon::AdjustWeight(float learningRate, float momentum)
{
	const float old = m_fWeight;
	const float change = m_pTarget->GetError() * m_pSource->GetActivation() * learningRate + m_fLastChange * momentum;
	m_fWeight += change;
	m_fLastChange = change;
	return old;
}

float AAxon::ComputeActivationInput()
{
	return m_pSource->GetActivation() * m_fWeight;
}

float AAxon::ComputeErrorInput()
{
	return m_pTarget->GetError() * m_fWeight;
}

// ASoma

ASoma::ASoma() : m_fActivation(0.0f), m_fError(0.0f)
{
}

ASoma::~ASoma() = default;

void ASoma::Create(float activation)
{
	m_fActivation = activation;
	m_fError = 0.0f;
}

void ASoma::AddInput(AAxon* axon)
{
	m_oInputs.InsertTail(new AxonNode(axon));
}

void ASoma::AddOutput(AAxon* axon)
{
	m_oOutputs.InsertTail(new AxonNode(axon));
}

void ASoma::DeleteOutputAxons()
{
	for (AxonNode* output = m_oOutputs.Begin(); output != m_oOutputs.End(); output = output->Next())
	{
		const auto& inputs = output->axon->Target()->m_oInputs;
		for (AxonNode* input = inputs.Begin(); input != inputs.End(); input = input->Next())
		{
			if (input->axon == output->axon)
			{
				input->axon = nullptr;
				break;
			}
		}
	}
	m_oOutputs.DeleteAll();
}

float ASoma::GetActivation()
{
	return m_fActivation;
}

float ASoma::SetActivation(float activation)
{
	const float old = m_fActivation;
	m_fActivation = activation;
	return old;
}

float ASoma::GetError()
{
	return m_fError;
}

float ASoma::SetError(float error)
{
	const float old = m_fError;
	m_fError = error;
	return old;
}

float ASoma::ComputeActivationSum()
{
	float sum = 0.0f;
	for (const AxonNode* node = m_oInputs.Begin(); node != m_oInputs.End(); node = node->Next())
		sum += node->axon->ComputeActivationInput();
	return sum;
}

float ASoma::ComputeError()
{
	float sum = 0.0f;
	for (const AxonNode* node = m_oOutputs.Begin(); node != m_oOutputs.End(); node = node->Next())
		sum += node->axon->ComputeErrorInput();
	return (1.0f - m_fActivation) * m_fActivation * sum;
}

float ASoma::ComputeDeltaError(float wanted)
{
	return (1.0f - m_fActivation) * m_fActivation * (wanted - m_fActivation);
}

void ASoma::AdjustInputWeights(float learningRate, float momentum)
{
	for (const AxonNode* node = m_oInputs.Begin(); node != m_oInputs.End(); node = node->Next())
		node->axon->AdjustWeight(learningRate, momentum);
}

float* ASoma::StoreInputWeights(float* weights)
{
	for (const AxonNode* node = m_oOutputs.Begin(); node != m_oOutputs.End(); node = node->Next())
		*weights++ = node->axon->GetWeight();
	return weights;
}

// ANeuralNetFile

ANeuralNetFile::ANeuralNetFile()
    : m_iLayerCount(0), m_piLayerSizes(nullptr), m_pfWeights(nullptr), m_iWeightCount(0), m_iLearningIterations(0)
{
}

ANeuralNetFile::~ANeuralNetFile()
{
	Clear();
}

void ANeuralNetFile::Clear()
{
	m_iLayerCount = 0;
	delete[] m_piLayerSizes;
	m_piLayerSizes = nullptr;
	delete[] m_pfWeights;
	m_pfWeights = nullptr;
	m_iWeightCount = 0; // the original keeps the old number
}

void ANeuralNetFile::CreateNetFile(int layerCount, int* layerSizes)
{
	Clear();
	if (layerCount < MIN_LAYERS)
		return;
	m_iLayerCount = layerCount;
	m_piLayerSizes = new int[static_cast<std::size_t>(layerCount)];
	for (int i = 0; i < layerCount; ++i)
		m_piLayerSizes[i] = layerSizes[i];
}

bool ANeuralNetFile::Assume(ANeuralNet* net)
{
	Clear();
	if (net == nullptr || net->m_oLayers.Count() == 0)
		return false;
	const Layers& layers = net->m_oLayers;
	m_iLearningIterations = net->GetLearningIterations();
	m_iLayerCount = layers.Count();
	m_piLayerSizes = new int[static_cast<std::size_t>(m_iLayerCount)];
	int* size = m_piLayerSizes;
	for (const SomaLayer* layer = layers.Begin(); layer != layers.End(); layer = layer->Next())
		*size++ = layer->somas.Count() - (layer == layers.Last() ? 0 : 1);
	m_iWeightCount = CountWeights(m_piLayerSizes, m_iLayerCount);
	m_pfWeights = new float[static_cast<std::size_t>(m_iWeightCount)];
	float* weights = m_pfWeights;
	for (const SomaLayer* layer = layers.Begin(); layer != layers.Last(); layer = layer->Next())
	{
		for (SomaNode* node = layer->somas.Begin(); node != layer->somas.End(); node = node->Next())
			weights = node->soma.StoreInputWeights(weights);
	}
	return true;
}

bool ANeuralNetFile::Read(const char* fileName)
{
	Clear();
	if (fileName == nullptr)
		return false;
	m_iLearningIterations = ReadInteger("LearningIters", "", fileName);
	const int layerCount = ReadInteger("Layers", "", fileName);
	bool isValid = layerCount >= MIN_LAYERS;
	std::vector<int> sizes;
	for (int i = 0; isValid && i < layerCount; ++i)
	{
		sizes.push_back(ReadInteger("LayerSize" + std::to_string(i), "0", fileName));
		isValid = sizes.back() > 0; // the original only refuses 0
	}
	if (isValid)
	{
		CreateNetFile(layerCount, sizes.data());
		m_iWeightCount = CountWeights(m_piLayerSizes, m_iLayerCount); // the original forgets this
		m_pfWeights = new float[static_cast<std::size_t>(m_iWeightCount)];
		for (int i = 0; i < m_iWeightCount; ++i)
			m_pfWeights[i] =
			    static_cast<float>(std::strtod(::Read("W" + std::to_string(i), "0.0f", fileName).c_str(), nullptr));
	}
	HUnloadFile();
	return isValid;
}

// The original changes the values one by one with WritePrivateProfileString, and always returns false.
bool ANeuralNetFile::Write(const char* fileName)
{
	if (m_iLayerCount < MIN_LAYERS || m_piLayerSizes == nullptr || m_pfWeights == nullptr || fileName == nullptr)
		return false;
	std::string text = "[NeuralNet]\r\n";
	const auto put = [&text](const std::string& key, const std::string& value) { text += key + "=" + value + "\r\n"; };
	put("LearningIters", std::to_string(m_iLearningIterations));
	put("Layers", std::to_string(m_iLayerCount));
	for (int i = 0; i < m_iLayerCount; ++i)
		put("LayerSize" + std::to_string(i), std::to_string(m_piLayerSizes[i]));
	const int weightCount = CountWeights(m_piLayerSizes, m_iLayerCount);
	for (int i = 0; i < weightCount; ++i)
	{
		TCString weight;
		weight.Format("%f", static_cast<double>(m_pfWeights[i]));
		put("W" + std::to_string(i), weight.GetString(0));
	}

	Toshi::TFile* file = Toshi::TFile::Create(TCString(fileName), CREATE);
	if (file == nullptr)
		return false;
	const int size = static_cast<int>(text.size());
	const bool isWritten = file->Write(text.data(), size) == size;
	file->Destroy();
	HUnloadFile(); // it may have the old text
	return isWritten;
}

int ANeuralNetFile::GetLayerCount()
{
	return m_iLayerCount;
}

int ANeuralNetFile::GetLayerSize(int layer)
{
	return m_piLayerSizes[layer];
}

int ANeuralNetFile::GetWeightCount()
{
	return m_iWeightCount;
}

int ANeuralNetFile::GetLearningIterations()
{
	return m_iLearningIterations;
}

bool ANeuralNetFile::ContainsWeights()
{
	return m_pfWeights != nullptr;
}

float ANeuralNetFile::GetWeight(int index)
{
	return m_pfWeights[index];
}

void ANeuralNetFile::SetWeight(int index, float weight)
{
	m_pfWeights[index] = weight;
}

// ANeuralNet

// The original leaves the numbers to Create.
ANeuralNet::ANeuralNet() : m_fLearningRate(0.0f), m_fMomentum(0.0f), m_iLearningIterations(0)
{
}

ANeuralNet::~ANeuralNet()
{
	for (SomaLayer* layer = m_oLayers.Begin(); layer != m_oLayers.End(); layer = layer->Next())
	{
		for (SomaNode* node = layer->somas.Begin(); node != layer->somas.End(); node = node->Next())
			node->soma.DeleteOutputAxons();
	}
}

void ANeuralNet::Create(ANeuralNetFile* file)
{
	const int layerCount = file->GetLayerCount();
	for (int i = 0; i < layerCount; ++i)
	{
		auto* layer = new SomaLayer();
		m_oLayers.InsertTail(layer);
		const int size = file->GetLayerSize(i);
		for (int j = 0; j < size; ++j)
			layer->somas.InsertTail(new SomaNode(0.0f));
		if (i != layerCount - 1)
			layer->somas.InsertHead(new SomaNode(1.0f));
	}
	if (m_oLayers.Count() != 0) // not checked in the original
	{
		int weight = 0;
		for (SomaLayer* from = m_oLayers.Begin(); from != m_oLayers.Last(); from = from->Next())
		{
			const SomaLayer* to = from->Next();
			for (SomaNode* source = from->somas.Begin(); source != from->somas.End(); source = source->Next())
			{
				for (SomaNode* target = AfterBias(m_oLayers, *to); target != to->somas.End(); target = target->Next())
				{
					auto* axon = new AAxon();
					axon->Create(&source->soma, &target->soma);
					source->soma.AddOutput(axon);
					target->soma.AddInput(axon);
					if (file->ContainsWeights())
						axon->SetWeight(file->GetWeight(weight));
					++weight;
				}
			}
		}
	}
	SetLearningRate(0.35f);
	SetMomentum(0.9f);
	SetLearningIterations(file->GetLearningIterations());
}

void ANeuralNet::Compute(float* inputs, float* outputs)
{
	ComputeActivations(m_oLayers, inputs, ComputeSigmoid);
	const SomaLayer* last = m_oLayers.Last();
	for (SomaNode* node = last->somas.Begin(); node != last->somas.End(); node = node->Next())
		*outputs++ = node->soma.GetActivation();
}

void ANeuralNet::Train(float* inputs, float* wantedOutputs)
{
	ComputeActivations(m_oLayers, inputs, ComputeSigmoid);
	const SomaLayer* last = m_oLayers.Last();
	for (SomaNode* node = last->somas.Begin(); node != last->somas.End(); node = node->Next())
		node->soma.SetError(node->soma.ComputeDeltaError(*wantedOutputs++));
	for (const SomaLayer* layer = last->Prev(); layer != m_oLayers.Begin(); layer = layer->Prev())
	{
		for (SomaNode* node = layer->somas.Begin(); node != layer->somas.End(); node = node->Next())
			node->soma.SetError(node->soma.ComputeError());
	}

	const int iterations = GetLearningIterations();
	const float learningRate = GetLearningRate(iterations);
	const float momentum = GetMomentum(iterations);
	for (const SomaLayer* layer = m_oLayers.Begin()->Next(); layer != m_oLayers.End(); layer = layer->Next())
	{
		for (SomaNode* node = layer->somas.Begin(); node != layer->somas.End(); node = node->Next())
			node->soma.AdjustInputWeights(learningRate, momentum);
	}
	IncreaseLearningIterations();
}

float ANeuralNet::Sigmoid(float value)
{
	return ComputeSigmoid(value);
}

float ANeuralNet::SWAF(float value)
{
	return value >= 0.0f ? 1.0f : 0.0f;
}

int ANeuralNet::GetLearningIterations()
{
	return m_iLearningIterations;
}

int ANeuralNet::IncreaseLearningIterations()
{
	return m_iLearningIterations++;
}

int ANeuralNet::SetLearningIterations(int iterations)
{
	const int old = m_iLearningIterations;
	m_iLearningIterations = iterations;
	return old;
}

float ANeuralNet::GetLearningRate(int)
{
	return m_fLearningRate;
}

float ANeuralNet::SetLearningRate(float rate)
{
	const float old = m_fLearningRate;
	m_fLearningRate = rate;
	return old;
}

float ANeuralNet::GetMomentum(int iterations)
{
	const float exponent = static_cast<float>(iterations) * -0.01f;
	return (1.0f - static_cast<float>(std::exp(static_cast<double>(exponent)))) * m_fMomentum;
}

float ANeuralNet::SetMomentum(float momentum)
{
	const float old = m_fMomentum;
	m_fMomentum = momentum;
	return old;
}

// ANeuralNetInterface

ANeuralNetInterface::ANeuralNetInterface()
    : m_pFile(nullptr), m_pNet(nullptr), m_iInputCount(0), m_iOutputCount(0), m_pfInputs(nullptr), m_pfOutputs(nullptr)
{
}

ANeuralNetInterface::~ANeuralNetInterface()
{
	DestroyNet();
	delete m_pFile;
}

void ANeuralNetInterface::DestroyNet()
{
	delete m_pNet;
	m_pNet = nullptr;
	delete[] m_pfInputs;
	m_pfInputs = nullptr;
	delete[] m_pfOutputs;
	m_pfOutputs = nullptr;
}

void ANeuralNetInterface::CreateNet(int inputCount, int outputCount, int hiddenLayerCount, ...)
{
	std::vector<int> sizes;
	std::va_list list;
	va_start(list, hiddenLayerCount);
	for (int i = 0; i < hiddenLayerCount; ++i)
		sizes.push_back(va_arg(list, int));
	va_end(list);
	CreateNet(inputCount, outputCount, hiddenLayerCount, static_cast<const int*>(sizes.data()));
}

void ANeuralNetInterface::CreateNet(int inputCount, int outputCount, int hiddenLayerCount, const int* hiddenLayerSizes)
{
	std::vector<int> sizes(1, inputCount);
	sizes.insert(sizes.end(), hiddenLayerSizes, hiddenLayerSizes + hiddenLayerCount);
	sizes.push_back(outputCount);
	ANeuralNetFile file;
	file.CreateNetFile(static_cast<int>(sizes.size()), sizes.data());
	if (file.GetLayerCount() == 0) // the original goes on with a network that can't be used
	{
		DestroyNet();
		return;
	}
	LoadNet(file);
}

bool ANeuralNetInterface::LoadNet(const TCString& fileName)
{
	DestroyNet();
	ANeuralNetFile* file = ReadNet(fileName);
	if (file == nullptr)
		return false;
	LoadNet(*file);
	delete file;
	return true;
}

bool ANeuralNetInterface::LoadNet(ANeuralNetFile& file)
{
	DestroyNet();
	m_pNet = new ANeuralNet();
	m_pNet->Create(&file);
	m_iInputCount = file.GetLayerSize(0);
	m_iOutputCount = file.GetLayerSize(file.GetLayerCount() - 1);
	// The original doesn't clear the arrays.
	m_pfInputs = new float[static_cast<std::size_t>(m_iInputCount)]();
	m_pfOutputs = new float[static_cast<std::size_t>(m_iOutputCount)]();
	return true;
}

ANeuralNetFile* ANeuralNetInterface::ReadNet(const TCString& fileName)
{
	auto* file = new ANeuralNetFile();
	if (file->Read(fileName.GetString(0)))
		return file;
	delete file;
	return nullptr;
}

void ANeuralNetInterface::SaveNet(const TCString& fileName)
{
	if (m_pNet == nullptr)
		return;
	ANeuralNetFile file;
	file.Assume(m_pNet);
	file.Write(fileName.GetString(0));
}

void ANeuralNetInterface::Compute()
{
	m_pNet->Compute(m_pfInputs, m_pfOutputs);
}

void ANeuralNetInterface::Compute(float* outputs)
{
	m_pNet->Compute(m_pfInputs, outputs);
}

void ANeuralNetInterface::LearnIteration()
{
	m_pNet->Train(m_pfInputs, m_pfOutputs);
}

int ANeuralNetInterface::GetIterations()
{
	return m_pNet->GetLearningIterations();
}

int ANeuralNetInterface::GetNumInputs()
{
	return m_iInputCount;
}

int ANeuralNetInterface::GetNumOutputs()
{
	return m_iOutputCount;
}

float* ANeuralNetInterface::GetInputArray()
{
	return m_pfInputs;
}

float* ANeuralNetInterface::GetOutputArray()
{
	return m_pfOutputs;
}

void ANeuralNetInterface::ClearInputArray()
{
	for (int i = 0; i < m_iInputCount; ++i)
		m_pfInputs[i] = 0.0f;
}

void ANeuralNetInterface::ClearOutputArray()
{
	for (int i = 0; i < m_iOutputCount; ++i)
		m_pfOutputs[i] = 0.0f;
}
