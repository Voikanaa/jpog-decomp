#pragma once

#include "common/layout.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TNodeList.h"

// Neural networks (SimJP.exe), which units can learn from. Neurons are somas; axons connect each soma of a layer with
// all of the next. The first soma of every layer but the last is a bias: always 1 and without inputs.

namespace Toshi
{
class TCString;
} // namespace Toshi

class ANeuralNet;
class ASoma;

namespace jpog
{
struct AxonNode;
struct SomaNode;
struct SomaLayer;
} // namespace jpog

class AAxon : public Toshi::TObject
{
public:
	AAxon();
	~AAxon() override;
	Toshi::TClass& GetClass() const override;

	static Toshi::TClass m_sClass;

	void Create(ASoma* source, ASoma* target); // with a small random weight
	void Init(float range);
	ASoma* Source();
	ASoma* Target();

	float GetWeight();
	float SetWeight(float weight); // returns the old one
	float AdjustWeight(float learningRate, float momentum);
	float ComputeActivationInput();
	float ComputeErrorInput();

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	float m_fWeight;
	float m_fLastChange;
	ASoma* m_pSource;
	ASoma* m_pTarget;
};

JPOG_ASSERT_SIZE(AAxon, 0x14);

class ASoma : public Toshi::TObject
{
public:
	ASoma();
	~ASoma() override; // with its axons on both sides
	Toshi::TClass& GetClass() const override;

	static Toshi::TClass m_sClass;

	void Create(float activation);
	void AddInput(AAxon* axon);
	void AddOutput(AAxon* axon);
	void DeleteOutputAxons();

	float GetActivation();
	float SetActivation(float activation); // returns the old one
	float GetError();
	float SetError(float error); // returns the old one

	float ComputeActivationSum();
	float ComputeError();                  // from the somas it leads to
	float ComputeDeltaError(float wanted); // of the last layer
	void AdjustInputWeights(float learningRate, float momentum);
	float* StoreInputWeights(float* weights); // of the axons that lead on; returns the end

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	float m_fActivation;
	float m_fError;
	Toshi::TNodeList<jpog::AxonNode> m_oInputs;
	Toshi::TNodeList<jpog::AxonNode> m_oOutputs;
};

JPOG_ASSERT_SIZE(ASoma, 0x2C);

// The layers of a network and the weights of its axons, as a file: an ini file with the section [NeuralNet].
class ANeuralNetFile : public Toshi::TObject
{
public:
	ANeuralNetFile();
	~ANeuralNetFile() override;
	Toshi::TClass& GetClass() const override;

	static Toshi::TClass m_sClass;

	void CreateNetFile(int layerCount, int* layerSizes); // without weights; needs three layers or more
	bool Assume(ANeuralNet* net);                        // copies its layers and weights
	bool Read(const char* fileName);
	bool Write(const char* fileName);

	int GetLayerCount();
	int GetLayerSize(int layer); // without the bias
	int GetWeightCount();
	int GetLearningIterations();
	bool ContainsWeights();
	float GetWeight(int index);
	void SetWeight(int index, float weight);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
	void Clear();

	int m_iLayerCount;
	int* m_piLayerSizes;
	float* m_pfWeights;
	int m_iWeightCount;
	int m_iLearningIterations;
};

JPOG_ASSERT_SIZE(ANeuralNetFile, 0x18);

class ANeuralNet : public Toshi::TObject
{
public:
	ANeuralNet();
	~ANeuralNet() override;
	Toshi::TClass& GetClass() const override;

	static Toshi::TClass m_sClass;

	void Create(ANeuralNetFile* file);
	void Compute(float* inputs, float* outputs);
	void Train(float* inputs, float* wantedOutputs);

	int GetLearningIterations();
	float GetLearningRate(int iterations); // always the same
	float GetMomentum(int iterations);     // rises with the iterations

private:
	friend class ANeuralNetFile;

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	float Sigmoid(float value);
	float SWAF(float value); // a step function; unused
	int IncreaseLearningIterations();
	int SetLearningIterations(int iterations);
	float SetLearningRate(float rate);
	float SetMomentum(float momentum);

	Toshi::TNodeList<jpog::SomaLayer> m_oLayers;
	float m_fLearningRate;
	float m_fMomentum;
	int m_iLearningIterations;
};

JPOG_ASSERT_SIZE(ANeuralNet, 0x20);

// A network with arrays for its inputs and outputs. LearnIteration takes the wanted outputs from the output array.
class ANeuralNetInterface : public Toshi::TObject
{
public:
	ANeuralNetInterface();
	~ANeuralNetInterface() override;
	Toshi::TClass& GetClass() const override;

	static Toshi::TClass m_sClass;

	void CreateNet(int inputCount, int outputCount, int hiddenLayerCount, ...); // then the sizes of the hidden layers
	void CreateNet(int inputCount, int outputCount, int hiddenLayerCount, const int* hiddenLayerSizes);
	bool LoadNet(const Toshi::TCString& fileName);
	bool LoadNet(ANeuralNetFile& file);
	void SaveNet(const Toshi::TCString& fileName);
	void DestroyNet();
	ANeuralNetFile* ReadNet(const Toshi::TCString& fileName); // null if it can't be read

	void Compute();
	void Compute(float* outputs);
	void LearnIteration();

	int GetIterations();
	int GetNumInputs();
	int GetNumOutputs();
	float* GetInputArray();
	float* GetOutputArray();
	void ClearInputArray();
	void ClearOutputArray();

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	ANeuralNetFile* m_pFile;
	ANeuralNet* m_pNet;
	int m_iInputCount;
	int m_iOutputCount;
	float* m_pfInputs;
	float* m_pfOutputs;
};

JPOG_ASSERT_SIZE(ANeuralNetInterface, 0x1C);
