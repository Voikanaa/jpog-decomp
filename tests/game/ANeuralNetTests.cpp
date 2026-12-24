// Neural networks and their files.

#include "game/ANeuralNet.h"
#include "game/PrivateProfile.h"
#include "game/TestGameKernel.h"
#include "render/GameFiles.h"
#include "toshi/kernel/strings/TCString.h"

#include <cmath>
#include <doctest/doctest.h>
#include <string>

using Toshi::TCString;

namespace
{

// Two inputs, a hidden layer of two and one output.
const char* const NETWORK = "[Other]\r\nLayers=9\r\n[NeuralNet]\r\nLearningIters=7\r\nLayers=3\r\nLayerSize0=2\r\n"
                            "LayerSize1=2\r\nLayerSize2=1\r\nW0=0.5\r\nW1=-1\r\nW2=2\r\nW3=0.25\r\nW4=-0.75\r\n"
                            "W5=1.5\r\nW6=0.125\r\nW7=1\r\nW8=-2\r\n[Last]\r\nW9=5\r\n";

double Sigmoid(double value)
{
	return 1.0 / (1.0 + std::exp(-value));
}

std::string FileName(const jpog::test::TemporaryFolder& folder, const char* name)
{
	return "abs:" + folder.Get().generic_string() + "/" + name;
}

void Write(const jpog::test::TemporaryFolder& folder, const char* name, const std::string& text)
{
	folder.Write(name, jpog::test::Bytes(text.begin(), text.end()));
}

} // namespace

TEST_CASE("HGetPrivateProfileString: values of ini files")
{
	const TestGameKernel kernel;
	const jpog::test::TemporaryFolder folder("jpog_neural_net");
	Write(folder, "a.ini", "[First]\r\nSize=1\r\n[Second]\r\nLong=abcdef\r\nx y=3\r\nEnd=last");
	Write(folder, "b.ini", "[First]\nSize=2\nMore=3\n");
	const std::string a = FileName(folder, "a.ini");
	const std::string b = FileName(folder, "b.ini");
	char value[5];
	const auto get = [&value](const char* section, const char* key, const std::string& file)
	{ return HGetPrivateProfileString(section, key, "none", value, sizeof(value), file.c_str()); };

	CHECK(get("First", "Size", a) == 1);
	CHECK(std::string(value) == "1");
	CHECK(get("Second", "Size", a) == 0);
	CHECK(std::string(value) == "none");
	CHECK(get("First", "Long", a) == 0); // in the next section
	CHECK(get("Second", "Long", a) == 4);
	CHECK(std::string(value) == "abcd");
	CHECK(get("Second", "ong", a) == 0);
	CHECK(get("Second", "End", a) == 4);
	CHECK(get("Third", "End", a) == 0);
	CHECK(get("First", "Size", b) == 1);
	CHECK(std::string(value) == "2");
	CHECK(get("First", "Size", FileName(folder, "missing.ini")) == 0);
	CHECK(std::string(value) == "none");
	HUnloadFile();
}

TEST_CASE("ANeuralNet: computing and learning")
{
	const TestGameKernel kernel;
	const jpog::test::TemporaryFolder folder("jpog_neural_net");
	Write(folder, "net.ini", NETWORK);
	ANeuralNetInterface net;
	REQUIRE(net.LoadNet(TCString(FileName(folder, "net.ini").c_str())));
	CHECK(net.GetNumInputs() == 2);
	CHECK(net.GetNumOutputs() == 1);
	CHECK(net.GetIterations() == 7);

	// Weights by source: the bias, then the inputs.
	double hidden[2][3] = {{0.5, 2.0, -0.75}, {-1.0, 0.25, 1.5}};
	double output[3] = {0.125, 1.0, -2.0};
	const double inputs[2] = {0.5, -1.0};
	net.GetInputArray()[0] = 0.5f;
	net.GetInputArray()[1] = -1.0f;
	double last[9] = {};
	const auto compute = [&](double* activation)
	{
		for (int i = 0; i < 2; ++i)
			activation[i] = Sigmoid(hidden[i][0] + hidden[i][1] * inputs[0] + hidden[i][2] * inputs[1]);
		return Sigmoid(output[0] + output[1] * activation[0] + output[2] * activation[1]);
	};
	for (int step = 0; step < 5; ++step)
	{
		CAPTURE(step);
		double activation[2];
		const double result = compute(activation);
		net.Compute();
		CHECK(net.GetOutputArray()[0] == doctest::Approx(result).epsilon(0.00001));

		net.GetOutputArray()[0] = 0.25f; // what it should learn
		net.LearnIteration();
		CHECK(net.GetIterations() == 8 + step);
		const double error = (1.0 - result) * result * (0.25 - result);
		const double momentum = (1.0 - std::exp((7 + step) * -0.01)) * 0.9;
		const double sources[3] = {1.0, activation[0], activation[1]};
		double hiddenErrors[2];
		for (int i = 0; i < 2; ++i)
			hiddenErrors[i] = (1.0 - activation[i]) * activation[i] * output[i + 1] * error;
		const double inputSources[3] = {1.0, inputs[0], inputs[1]};
		const auto adjust = [momentum](double& weight, double& change, double strength)
		{
			change = 0.35 * strength + momentum * change;
			weight += change;
		};
		for (int i = 0; i < 3; ++i)
		{
			adjust(output[i], last[i], error * sources[i]);
			adjust(hidden[0][i], last[3 + i], hiddenErrors[0] * inputSources[i]);
			adjust(hidden[1][i], last[6 + i], hiddenErrors[1] * inputSources[i]);
		}
	}

	// Saved and loaded again it does the same.
	const TCString saved(FileName(folder, "saved.ini").c_str());
	net.SaveNet(saved);
	net.Compute();
	ANeuralNetInterface copy;
	REQUIRE(copy.LoadNet(saved));
	CHECK(copy.GetIterations() == 12);
	copy.GetInputArray()[0] = 0.5f;
	copy.GetInputArray()[1] = -1.0f;
	float result = 0.0f;
	copy.Compute(&result);
	CHECK(result == doctest::Approx(net.GetOutputArray()[0]).epsilon(0.00001));
	CHECK(copy.GetOutputArray()[0] == 0.0f);
}

TEST_CASE("ANeuralNet: new networks learn a rule")
{
	const TestGameKernel kernel;
	ANeuralNetInterface net;
	const int hidden[] = {4};
	net.CreateNet(2, 1, 1, hidden);
	CHECK(net.GetIterations() == 0);
	const float table[][3] = {{0, 0, 0}, {0, 1, 1}, {1, 0, 1}, {1, 1, 1}}; // or
	for (int i = 0; i < 4000; ++i)
	{
		const float* row = table[i % 4];
		net.GetInputArray()[0] = row[0];
		net.GetInputArray()[1] = row[1];
		net.GetOutputArray()[0] = row[2];
		net.LearnIteration();
	}
	for (const float* row : table)
	{
		net.GetInputArray()[0] = row[0];
		net.GetInputArray()[1] = row[1];
		net.Compute();
		CHECK(std::abs(net.GetOutputArray()[0] - row[2]) < 0.2f);
	}
	net.ClearInputArray();
	net.ClearOutputArray();
	CHECK(net.GetInputArray()[0] == 0.0f);
	CHECK(net.GetOutputArray()[0] == 0.0f);

	net.CreateNet(3, 2, 2, 5, 4); // the sizes of the hidden layers as arguments
	CHECK(net.GetNumInputs() == 3);
	CHECK(net.GetNumOutputs() == 2);
	net.CreateNet(3, 2, 0, hidden); // needs a hidden layer
	CHECK(net.GetInputArray() == nullptr);
}

TEST_CASE("ANeuralNetFile: what can be read")
{
	const TestGameKernel kernel;
	const jpog::test::TemporaryFolder folder("jpog_neural_net");
	Write(folder, "net.ini", NETWORK);
	Write(folder, "short.ini", "[NeuralNet]\r\nLayers=2\r\nLayerSize0=1\r\nLayerSize1=1\r\n");
	Write(folder, "gap.ini", "[NeuralNet]\r\nLayers=3\r\nLayerSize0=1\r\nLayerSize1=1\r\n");
	ANeuralNetFile file;
	CHECK_FALSE(file.Read(nullptr));
	CHECK_FALSE(file.Read(FileName(folder, "short.ini").c_str()));
	CHECK_FALSE(file.Read(FileName(folder, "gap.ini").c_str()));
	CHECK_FALSE(file.ContainsWeights());
	CHECK_FALSE(file.Write(FileName(folder, "none.ini").c_str()));
	REQUIRE(file.Read(FileName(folder, "net.ini").c_str()));
	CHECK(file.GetLayerCount() == 3);
	CHECK(file.GetLayerSize(1) == 2);
	CHECK(file.GetWeightCount() == 9);
	CHECK(file.GetWeight(8) == -2.0f);
	file.SetWeight(8, 3.0f);

	ANeuralNet net;
	net.Create(&file);
	ANeuralNetFile copy;
	CHECK_FALSE(copy.Assume(nullptr));
	REQUIRE(copy.Assume(&net));
	CHECK(copy.GetLearningIterations() == 7);
	CHECK(copy.GetLayerSize(0) == 2);
	CHECK(copy.GetLayerSize(2) == 1);
	REQUIRE(copy.GetWeightCount() == 9);
	for (int i = 0; i < 9; ++i)
		CHECK(copy.GetWeight(i) == file.GetWeight(i));

	ANeuralNetInterface reader;
	CHECK(reader.ReadNet(TCString(FileName(folder, "gap.ini").c_str())) == nullptr);
	CHECK_FALSE(reader.LoadNet(TCString(FileName(folder, "gap.ini").c_str())));
}
