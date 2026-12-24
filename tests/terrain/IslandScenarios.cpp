#include "terrain/IslandScenarios.h"

#include "simjpterrain/APerlinNoise.h"
#include "simjpterrain/ASimJPHeightFieldGeneration.h"
#include "simjpterrain/ASimJPRiverGeneration.h"
#include "simjpterrain/ASimJPTendrilsGeneration.h"
#include "terrain/TerrainLog.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/strings/TCString.h"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

using namespace Toshi;

namespace jpog::test
{

namespace
{

using Field = ASimJPHeightFieldGeneration;

// Our own numbers, so that both versions get the same.
class Numbers
{
public:
	explicit Numbers(unsigned int seed) { m_oRandom.SetSeed(seed); }
	int Int(int min, int max) { return m_oRandom.GetInt(min, max); }
	float Float(float min, float max) { return m_oRandom.GetFloatMinMax(min, max); }

private:
	TRandom m_oRandom;
};

// The original doesn't set the seed of a new field.
class ZeroedField : public Field
{
public:
	using Field::Field;
	static void* operator new(std::size_t size) { return std::memset(::operator new(size), 0, size); }
	static void operator delete(void* memory) { ::operator delete(memory); }
};

void LogField(const char* name, Field& field, bool scratch = false)
{
	std::vector<float> values;
	for (int x = 0; x < field.GetWidth(); ++x)
	{
		for (int y = 0; y < field.GetHeight(); ++y)
			values.push_back(scratch ? field.GetScratchData(x, y) : field.GetData(x, y));
	}
	LogValues(name, values);
}

void LogFields(const char* name, Field& field)
{
	LogField(name, field);
	LogField("  scratch pad", field, true);
}

void Fill(Field& field, Numbers& numbers, float min, float max)
{
	for (int x = 0; x < field.GetWidth(); ++x)
	{
		for (int y = 0; y < field.GetHeight(); ++y)
			field.SetData(x, y, numbers.Float(min, max));
	}
}

// The original doesn't set the heights of a new field and scratch pad either.
std::unique_ptr<Field> CreateField(int width, int height, Numbers& numbers, float min = 0.0f, float max = 1.0f)
{
	std::unique_ptr<Field> field = std::make_unique<ZeroedField>(width, height);
	field->EnableScratchPad();
	for (int x = 0; x < width; ++x)
	{
		for (int y = 0; y < height; ++y)
			field->SetScratchData(x, y, 0.0f);
	}
	Fill(*field, numbers, min, max);
	return field;
}

void LogNoise()
{
	Numbers numbers(1);
	for (unsigned int seed : {1u, 2u, 0xdeadbeefu})
	{
		APerlinNoise noise(seed);
		std::vector<float> values;
		for (int i = 0; i < 2000; ++i)
		{
			float point[] = {numbers.Float(-300.0f, 300.0f), numbers.Float(-300.0f, 300.0f),
			                 numbers.Float(-300.0f, 300.0f)};
			values.push_back(noise.noise1(point[0]));
			values.push_back(noise.noise2(point));
			values.push_back(noise.noise2(point[0], point[1]));
			values.push_back(noise.noise3(point));
			values.push_back(noise.GetPerlinNoise(point[0], point[1]));
			noise.normalize2(point);
			noise.normalize3(point);
			values.insert(values.end(), point, point + 3);
		}
		LogValues("noise", values);
		values.clear();
		noise.InitializePerlinNoise(5, 2.17f, 0.6f, 3.5f, -7.25f, 1.0f, 1.0f, 17.0f, 23.0f);
		for (int i = 0; i < 2000; ++i)
			values.push_back(noise.GetPerlinNoise(numbers.Float(-300.0f, 300.0f), numbers.Float(-300.0f, 300.0f)));
		LogValues("noise with octaves", values);
	}

	APerlinNoise texture(5);
	texture.InitializeTexture(77, 4, 2.0f, 0.5f, 0.0f, 0.0f, 1.0f, 1.0f, 40.0f, 30.0f);
	std::vector<float> texels;
	for (unsigned int x = 0; x < 17; ++x)
	{
		for (unsigned int y = 0; y < 17; ++y)
		{
			const unsigned char* section = texture.GetSectionTexture(x, y);
			for (int i = 0; i < 17 * 17; ++i)
				texels.push_back(section[i]);
		}
	}
	LogValues("texture", texels);
	texels.clear();
	for (int i = 0; i < 5000; ++i)
	{
		texels.push_back(texture.GetCurSectionTextureValue(numbers.Int(0, 40), numbers.Int(-20, 40),
		                                                   numbers.Int(0, 300), numbers.Int(0, 300)));
		texels.push_back(
		    texture.GetCurSectionTextureValue(numbers.Float(-500.0f, 500.0f), numbers.Float(-500.0f, 500.0f)));
	}
	LogValues("texels", texels);
}

void LogFilters(const std::string& folder)
{
	Numbers numbers(2);
	const auto run =
	    [&](const char* name, const auto& change, float min = -1.0f, float max = 2.0f, int width = 48, int height = 48)
	{
		std::unique_ptr<Field> field = CreateField(width, height, numbers, min, max);
		change(*field);
		LogFields(name, *field);
	};
	run("random", [](Field&) {});
	for (const int size : {1, 2, 3, 5, 6, 9})
		run("Average", [size](Field& field) { field.Average(size); });
	for (const int size : {3, 4, 5, 9})
		run("AverageWithoutEdgeCase", [size](Field& field) { field.AverageWithoutEdgeCase(size); });
	for (const float size : {1.0f, 1.5f, 2.0f, 3.3f, 4.0f, 5.9f, 8.0f})
		run("AverageSubPixel", [size](Field& field) { field.AverageSubPixel(size); });
	run("AverageCircleRegion", [](Field& field) { field.AverageCircleRegion(20, 25, 12, -1, 3); });
	run("AverageCircleRegion", [](Field& field) { field.AverageCircleRegion(2, 45, 9, 14, 5); });
	for (const int size : {1, 3, 6, 11})
		run("HeightBasedSmooth", [size](Field& field) { field.HeightBasedSmooth(size, 0.3f); }, 0.0f, 1.0f);
	run("ScaleAndTranslate", [](Field& field) { field.ScaleAndTranslate(0.37f, -0.11f); });
	run("Scale", [](Field& field) { field.Scale(1.7f); });
	run("TranslateHeight", [](Field& field) { field.TranslateHeight(-0.7f); });
	run("Invert", [](Field& field) { field.Invert(); });
	run("ChopNegative", [](Field& field) { field.ChopNegative(); });
	run("ChopAboveOne", [](Field& field) { field.ChopAboveOne(); });
	run("Normalize", [](Field& field) { field.Normalize(); });
	run("SetAllZero", [](Field& field) { field.SetAllZero(); });
	run("LowerDepthResolution", [](Field& field) { field.LowerDepthResolution(13); });
	run("EmphasizeCenter", [](Field& field) { field.EmphasizeCenter(1.3f); }, -1.0f, 2.0f, 40, 50);
	run("FlipXY", [](Field& field) { field.FlipXY(); });
	run("SwapBuffers", [](Field& field) { field.SwapBuffers(); });
	for (const int smoothness : {1, 4, 6, 9})
		run("SetEdgesZero", [smoothness](Field& field) { field.SetEdgesZero(3, smoothness); }, -1.0f, 2.0f, 40, 51);
	for (const auto type : {THICKEN_MORE_IN_CENTER, THICKEN_MORE_AT_EDGES, THICKEN_EVENLY})
		run("Thicken", [type](Field& field) { field.Thicken(0.98f, 6, type, 1); }, 0.0f, 1.0f);
	run("Thicken", [](Field& field) { field.Thicken(0.9f, 2, THICKEN_EVENLY, 0); }, 0.0f, 1.0f, 30, 44);
	run(
	    "SobelDualEdgeMask",
	    [&](Field& field)
	    {
		    std::vector<float> source;
		    for (int i = 0; i < 21 * 21; ++i)
			    source.push_back(numbers.Float(-3.0f, 3.0f));
		    field.SobelDualEdgeMask(source.data());
	    },
	    0.0f, 1.0f, 19, 19);
	run("SquareSmooth", [](Field& field) { field.SquareSmooth(4, 0, 30, 48, 5); });

	const ASimJPHeightFieldGenerationPosEnum positions[] = {POSITION_CENTER,       POSITION_TOP_LEFT,
	                                                        POSITION_TOP_RIGHT,    POSITION_BOTTOM_LEFT,
	                                                        POSITION_BOTTOM_RIGHT, POSITION_OFFSET};
	for (const auto position : positions)
	{
		for (int operation = OPERATION_AVERAGE; operation <= OPERATION_MULTIPLY; ++operation)
		{
			for (const bool onlyAboveZero : {false, true})
			{
				if (operation == OPERATION_COPY && onlyAboveZero)
					continue; // the original copies nothing
				run("Add",
				    [&](Field& field)
				    {
					    std::unique_ptr<Field> other = CreateField(20, 20, numbers, -1.0f, 3.0f);
					    field.Add(other.get(), position, static_cast<ASimJPHeightFieldGenerationOperEnum>(operation),
					              0.3f, numbers.Int(-10, 40), numbers.Int(-10, 40), onlyAboveZero);
				    });
			}
		}
	}

	std::unique_ptr<Field> field = CreateField(33, 47, numbers, -12.0f, 25.0f);
	std::unique_ptr<Field> copy(field->Copy());
	LogField("Copy", *copy);
	copy.reset(field->CopyRegion(-3, 5, 20, 90));
	LogField("CopyRegion", *copy);
	std::vector<float> values = {field->GetMagnitude(), field->CalcPercentageLand(1.0f)};
	for (int i = 0; i < 200; ++i)
		values.push_back(field->AveragePoint(numbers.Int(0, 33), numbers.Int(0, 47), numbers.Int(1, 9)));
	for (unsigned int x = 0; x < 33; ++x)
	{
		for (unsigned int y = 0; y < 47; ++y)
			values.push_back(field->IsBuildableArea(x, y) ? 1.0f : 0.0f);
	}
	LogValues("values", values);

	const auto save = [&](const char* name, const auto& write)
	{
		const std::string path = folder + "/" + name;
		write(TCString(("abs:" + path).c_str()));
		LogFile(name, path);
	};
	save("map.ppm", [&](const TCString& path) { field->SaveAsPPM(path, true, true); });
	save("gray.ppm", [&](const TCString& path) { field->SaveAsPPM(path, true, false); });
	save("raw.ppm", [&](const TCString& path) { field->SaveAsPPM(path, false, false); });
	save("error.ppm", [&](const TCString& path) { field->SaveAsErrorPPM(path, 1, 2, 3, 4, true); });
	save("full.hm", [&](const TCString& path) { field->SaveAsFullQuality(path); });
	Field loaded(33, 47);
	LogValue("LoadFullQuality", loaded.LoadFullQuality(TCString(("abs:" + folder + "/full.hm").c_str())));
	LogField("loaded", loaded);
	LogValue("LoadPPM", loaded.LoadPPM(TCString(("abs:" + folder + "/gray.ppm").c_str()), false));
	LogField("loaded", loaded);
	Field resized(50, 4); // the original frees rows it doesn't have if the picture is wider
	LogValue("LoadPPM", resized.LoadPPM(TCString(("abs:" + folder + "/map.ppm").c_str()), true));
	LogField("resized", resized);
	LogValue("no file", loaded.LoadPPM(TCString(("abs:" + folder + "/none.ppm").c_str()), false));
}

void LogParts()
{
	Numbers numbers(3);
	for (unsigned int seed = 1; seed < 20; ++seed)
	{
		Field::m_oRand.SetSeed(seed);
		ASimJPRiverGeneration river(numbers.Int(2, 120), numbers.Float(1.0f, 80.0f), numbers.Float(0.0f, 60.0f),
		                            numbers.Float(0.0f, 60.0f), numbers.Float(0.0f, 60.0f), numbers.Float(0.0f, 60.0f),
		                            0.0f, 0.0f, 63.0f, 63.0f);
		std::vector<float> values;
		for (int i = 0; i < river.GetNoOfPoints(); ++i)
		{
			float x;
			float y;
			river.GetPoint(i, x, y);
			values.push_back(x);
			values.push_back(y);
		}
		LogValues("river", values);
		std::unique_ptr<Field> thin(river.ConvertToHeightField(64, 64, false));
		LogField("river as field", *thin);
		std::unique_ptr<Field> thick(river.ConvertToHeightField(64, 64, true));
		LogField("wide river as field", *thick);
		std::unique_ptr<Field> land = CreateField(64, 64, numbers, 0.9f, 1.0f);
		land->ConvertToHeightField(&river, seed % 3 != 0, numbers.Float(0.5f, 1.2f), numbers.Float(0.5f, 1.2f));
		LogFields("river in land", *land);

		ASimJPTendrilsGeneration tendrils(static_cast<short>(numbers.Int(1, 6)), 0.2f, 8, 3, 0.5f, 1.0f,
		                                  numbers.Int(1, 20), 0.6f);
		values.clear();
		for (const bool normalized : {false, true})
		{
			if (normalized)
				tendrils.Normalize();
			for (int i = 0; i < tendrils.GetNumberOfTendrils(); ++i)
			{
				ASimJPTendrilsGeneration::ASimJPSingleTendril* tendril = tendrils.GetTendril(i);
				tendril->ResetTraversal();
				while (const auto* next = tendril->GetNext())
				{
					for (const float value :
					     {next->m_fX, next->m_fY, next->m_fDirectionX, next->m_fDirectionY, next->m_fLength})
						values.push_back(value);
				}
			}
		}
		LogValues("tendrils", values);
		std::unique_ptr<Field> mountain = CreateField(64, 64, numbers, 0.0f, 3.0f);
		mountain->ConvertToHeightField(&tendrils, 40, 40, 30, 33, seed % 4 != 0, 2.5f, 5.0f);
		LogFields("tendrils in land", *mountain);

		std::unique_ptr<Field> peaks = CreateField(96, 96, numbers, 0.0f, 2.0f);
		peaks->CreateMountain(4, 10, 12, numbers.Int(4, 80), 0.6f, 1.0f, seed % 2 == 0, seed % 3 == 0);
		LogFields("mountain", *peaks);

		std::unique_ptr<Field> circle = CreateField(40, 40, numbers);
		circle->CreateCircle(static_cast<unsigned int>(numbers.Int(4, 40)),
		                     static_cast<unsigned int>(numbers.Int(4, 40)), seed % 2 == 0);
		LogFields("circle", *circle);
		float x = 0.0f;
		circle->GetInlandMountainPos(x, 0.0f, 3);
		LogValue("GetInlandMountainPos", x);
	}
}

void LogIslandSteps()
{
	Numbers numbers(4);
	for (unsigned int seed = 1; seed < 9; ++seed)
	{
		Field::m_oRand.SetSeed(seed);
		constexpr unsigned int SIZE = 256;
		std::unique_ptr<Field> field = CreateField(SIZE, SIZE, numbers);
		field->CreateIslandShape(SIZE * (seed % 2 + 1), SIZE, numbers.Float(1.0f, 12.0f),
		                         seed % 3 == 0 ? Field::ISLAND_SHAPE_ROUND : Field::ISLAND_SHAPE_SQUARE);
		LogFields("CreateIslandShape", *field);
		constexpr int RIVERS = 4;
		TVector2 starts[RIVERS];
		TVector2 ends[RIVERS];
		field->CreateRivers(SIZE, SIZE, starts, ends, RIVERS, static_cast<int>(seed % 4));
		LogFields("CreateRivers", *field);
		std::vector<float> values;
		for (int i = 0; i < RIVERS; ++i)
		{
			for (const TVector2* point : {starts, ends})
			{
				values.push_back(point[i](0));
				values.push_back(point[i](1));
			}
			// The original looks further than the end, also outside the field.
			TVector2 start(5.0f, starts[i](0) * 0.3f + 90.0f);
			TVector2 end(225.0f, ends[i](1) * 0.3f + 90.0f);
			if (i >= RIVERS / 2)
			{
				start.Set(start(1), start(0));
				end.Set(end(1), end(0));
			}
			values.push_back(field->GetNewRiverPositions(SIZE, SIZE, start, end, i % 2 == 0) ? 1.0f : 0.0f);
			values.insert(values.end(), {start(0), start(1), end(0), end(1)});
		}
		LogValues("rivers", values);

		constexpr int MOUNTAINS = 5;
		TVector2 positions[MOUNTAINS];
		for (TVector2& position : positions)
			position.Set(0.0f, 0.0f);
		float sizes[MOUNTAINS];
		float* sizeData = sizes;
		field->CalcMountainInfo(SIZE, SIZE, positions, sizeData, MOUNTAINS, 60, 0.4f, numbers.Float(0.5f, 1.0f));
		values.clear();
		for (int i = 0; i < MOUNTAINS; ++i)
			values.insert(values.end(), {positions[i](0), positions[i](1), sizes[i]});
		LogValues("mountains", values);
		field->AddHills(SIZE, SIZE, 12.0f, 0.5f, 1.0f, starts, ends, RIVERS);
		LogFields("AddHills", *field);
		field->AddDeepOcean(SIZE, SIZE, 0.0f);
		LogFields("AddDeepOcean", *field);
	}
}

void LogIslands()
{
	Numbers numbers(5);
	for (unsigned int seed = 100; seed < 106; ++seed)
	{
		std::unique_ptr<Field> island = CreateField(512, 512, numbers);
		island->CreateEntireIsland(seed, 0.5f, 1.0f, 6.0f, 10.0f, 3, 100, 40, numbers.Int(0, 4), 2, 0.5f, 0.8f, 0.3f);
		LogFields("island", *island);
		std::unique_ptr<Field> preview = CreateField(128, 128, numbers);
		preview->CreatePreviewIsland(512, 512, seed, 0.5f, 1.0f, 6.0f, 10.0f, 3, 100, 40, numbers.Int(0, 4), 2, 0.5f,
		                             0.8f, 0.3f);
		LogFields("preview", *preview);
	}
}

// The game doesn't have the pictures of the island any more, so this makes some.
void LogIslaNublar(const std::string& folder)
{
	Numbers numbers(6);
	constexpr int SIZE = 1024;
	std::unique_ptr<Field> shape = CreateField(SIZE, SIZE, numbers, 0.0f, 0.0f);
	std::unique_ptr<Field> distance = CreateField(SIZE, SIZE, numbers, 0.0f, 0.0f);
	for (int x = 100; x < SIZE - 100; ++x)
	{
		for (int y = 40; y < SIZE - 90; ++y)
		{
			const auto toCoast = static_cast<float>(std::min(std::min(x - 100, SIZE - 100 - x), y - 40));
			shape->SetData(x, y, std::min(toCoast * 0.04f, 1.0f));
			distance->SetData(x, y, std::min(toCoast * 0.002f, 1.0f));
		}
	}
	shape->SaveAsPPM(TCString(("abs:" + folder + "/Data/nu_shhm.ppm").c_str()), false, false);
	distance->SaveAsPPM(TCString(("abs:" + folder + "/Data/nu_shsp.ppm").c_str()), false, false);
	std::unique_ptr<Field> island = CreateField(SIZE, SIZE, numbers);
	island->CreateIslaNublar();
	LogFields("Isla Nublar", *island);
}

} // namespace

void LogIslandGeneration(const std::string& folder)
{
	LogNoise();
	LogFilters(folder);
	LogParts();
	LogIslandSteps();
	LogIslands();
	LogIslaNublar(folder);
}

} // namespace jpog::test
