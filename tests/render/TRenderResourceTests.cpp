#include "render/OriginalRender.h"
#include "toshi/render/TIndexPoolResource.h"
#include "toshi/render/TMaterial.h"
#include "toshi/render/TMesh.h"
#include "toshi/render/TRenderAdapter.h"
#include "toshi/render/TTextureResource.h"
#include "toshi/render/TVertexPoolResource.h"

#include <cstring>
#include <doctest/doctest.h>
#include <memory>
#include <new>
#include <string>
#include <vector>

using namespace jpog::test;
using namespace Toshi;

namespace
{

class FakeMaterial : public TMaterial
{
public:
	using TMaterial::SetShader;
};

class FakeMesh : public TMesh
{
public:
	using TMesh::SetMaterial;
	using TMesh::SetShader;
	bool Render() override { return TMesh::Render(); }
};

class FakeShader : public TShader
{
public:
	void Render(TRenderPacket*) override {}
};

class FakeTexture : public TTextureResource
{
public:
	int GetWidth() override { return 16; }
	int GetHeight() override { return 8; }
	bool Create(const char* name, unsigned int flags) override { return TTextureResource::Create(name, flags); }
	bool Create(void* data, unsigned int size, unsigned int width, unsigned int height, unsigned int flags) override
	{
		return TTextureResource::Create(data, size, width, height, flags);
	}
};

class FakeTextureFactory : public TTextureFactory
{
public:
	using TTextureFactory::HashName;
	using TTextureFactory::RegisterTexture;
	TTextureResource* CreateTextureFromFile(const char*, unsigned int) override { return nullptr; }
	TTextureResource* CreateTextureFromMemory(void*, unsigned int, unsigned int, unsigned int, unsigned int) override
	{
		return nullptr;
	}
	TTextureResource* CreateEx(void*, unsigned int, unsigned int, unsigned int, unsigned int, TTEXTURERESOURCEFORMAT,
	                           unsigned int) override
	{
		return nullptr;
	}
};

class FakeIndexPool : public TIndexPoolResourceInterface
{
public:
	using TIndexPoolResourceInterface::Create;
	using TIndexPoolResourceInterface::OnDestroy;
	bool Lock(LockBuffer*) override { return false; }
	void Unlock(unsigned short) override {}
};

class FakeVertexPool : public TVertexPoolResourceInterface
{
public:
	using TVertexPoolResourceInterface::Create;
	using TVertexPoolResourceInterface::OnDestroy;
	bool Lock(LockBuffer*) override { return false; }
	void Unlock(unsigned short) override {}
};

class FakeIndexFactory : public TIndexFactoryResourceInterface
{
public:
	TIndexPoolResourceInterface* CreatePool(unsigned short count, unsigned int flags) override
	{
		return TIndexFactoryResourceInterface::CreatePool(count, flags);
	}
};

class FakeVertexFactory : public TVertexFactoryResourceInterface
{
public:
	TVertexPoolResourceInterface* CreatePool(unsigned short count, unsigned int flags) override
	{
		return TVertexFactoryResourceInterface::CreatePool(count, flags);
	}
};

} // namespace

// ---------------------------------------------------------------------------------------------
// Unit tests (all platforms)
// ---------------------------------------------------------------------------------------------

TEST_SUITE("Render resources")
{
	TEST_CASE("materials and meshes")
	{
		FakeMaterial material;
		FakeShader shader;
		FakeMesh mesh;
		material.SetFlags(5);
		material.SetFlag(2, true);
		material.SetFlag(4, false);
		CHECK(material.GetFlags() == 3);
		material.SetNumTextures(4);
		CHECK(material.GetNumTextures() == 4);
		material.SetShader(&shader);
		mesh.SetMaterial(&material);
		mesh.SetShader(material.GetShader());
		CHECK(mesh.GetMaterial() == &material);
		CHECK(mesh.GetShader() == &shader);
		CHECK(mesh.Render());
		CHECK(TClass::Find("TMaterial", nullptr) == &TMaterial::m_sClass);
		CHECK(TMaterial::m_sClass.CreateObject() == nullptr);
	}

	TEST_CASE("pools count in their factory")
	{
		FakeVertexFactory factory;
		TVertexFactoryFormat format{};
		format.m_uiNumStreams = 1;
		format.m_aStreams[0].uiVertexSize = 24;
		CHECK(factory.Create(&format, 11000, 3));
		CHECK(factory.IsCreated());
		CHECK(factory.GetVertexFormat()->m_aStreams[0].uiVertexSize == 24);
		CHECK(factory.GetMaxStaticVertices() == 11000);
		CHECK(factory.GetFlags() == 3);
		FakeVertexPool pool;
		CHECK(pool.Create(&factory, 100, 2));
		CHECK(pool.GetFactory() == &factory);
		CHECK(pool.GetMaxVertices() == 100);
		CHECK(pool.GetNumVertices() == 0);
		CHECK(pool.GetFlags() == 2);
		CHECK_FALSE(pool.IsLocked());
		CHECK(factory.CreatePool(100, 2) == nullptr);
		pool.OnDestroy();
		CHECK_FALSE(pool.IsCreated());

		FakeIndexFactory indexFactory;
		CHECK(static_cast<TIndexFactoryResourceInterface&>(indexFactory).Create(500, 1));
		CHECK(indexFactory.GetMaxStaticIndices() == 500);
		FakeIndexPool indexPool;
		CHECK(indexPool.Create(&indexFactory, 70000, 1)); // cut to 16 bits
		CHECK(indexPool.GetMaxIndices() == 70000 - 65536);
	}

	TEST_CASE("textures by name")
	{
		FakeTextureFactory factory;
		FakeTexture a, b, c;
		CHECK(factory.FindTexture("a.tga") == nullptr);
		CHECK(factory.RegisterTexture("a.tga", &a)->GetTexture() == &a);
		factory.RegisterTexture("tga.a", &b); // the same hash
		factory.RegisterTexture("a.tga", &c); // the last one registered wins
		CHECK(factory.FindTexture("a.tga") == &c);
		CHECK(factory.FindTexture("tga.a") == &b);
		CHECK(factory.FindTexture("A.tga") == nullptr); // another hash
		factory.DeregisterTexture(&c);
		CHECK(factory.FindTexture("a.tga") == &a);
		CHECK(std::string(a.GetNameEntry()->GetName()) == "a.tga");
		factory.RegisterTexture(std::string(50, 'x').c_str(), &c);
		CHECK(std::string(c.GetNameEntry()->GetName()).empty());
		factory.Dump();
		for (FakeTexture* texture : {&a, &b, &c})
			factory.DeregisterTexture(texture);
		CHECK(a.GetNameEntry() == nullptr);
		CHECK(a.SetAddressModeMode(TTextureResource::ADDRESSMODE_CLAMP) == TTextureResource::ADDRESSMODE_CLAMP);
		CHECK(a.GetAddressMode() == TTextureResource::ADDRESSMODE_CLAMP);
	}
}

// ---------------------------------------------------------------------------------------------
// Differential tests against the original DLL (x86)
// ---------------------------------------------------------------------------------------------

#if JPOG_HAS_ORIGINAL_MODULES

namespace
{

// Constructs a Fake and an original object over the same garbage and compares what follows the
// tree links. The rest of the name (ours is cleared, the original's isn't) is left out.
template <class Fake> void CompareConstructors(const char* constructor)
{
	CAPTURE(constructor);
	const auto theirs = std::make_unique<unsigned char[]>(sizeof(Fake));
	const auto ours = std::make_unique<unsigned char[]>(sizeof(Fake));
	std::memset(theirs.get(), 0xCD, sizeof(Fake));
	std::memset(ours.get(), 0xCD, sizeof(Fake));
	OriginalRender<Method<void*>>(constructor)(theirs.get());
	auto* fake = new (ours.get()) Fake();
	CHECK(theirs[0x1C] == ours[0x1C]);
	CHECK(std::memcmp(theirs.get() + 0x10, ours.get() + 0x10, 0x0C) == 0);
	CHECK(std::memcmp(theirs.get() + 0x2B, ours.get() + 0x2B, 0x30 - 0x2B) == 0);
	for (std::size_t offset = 0x30; offset < sizeof(Fake); offset += 2)
	{
		CAPTURE(offset);
		std::uint16_t their, our;
		std::memcpy(&their, theirs.get() + offset, 2);
		std::memcpy(&our, ours.get() + offset, 2);
		if (their != 0xCDCD) // padding
			CHECK(their == our);
	}
	fake->~Fake();
}

void CompareClass(const char* symbol, const TClass& ours)
{
	CAPTURE(symbol);
	const auto* theirs = OriginalRender<const TClass*>(symbol);
	CHECK(std::string(theirs->GetName()) == ours.GetName());
	CHECK(theirs->GetVersion() == ours.GetVersion());
	CHECK(std::string(theirs->GetParent()->GetName()) == ours.GetParent()->GetName());
}

} // namespace

TEST_SUITE("Render resources (differential)" * doctest::skip(RenderInterfaceMissing()))
{
	TEST_CASE("constructors and classes")
	{
		CompareConstructors<FakeMaterial>("??0TMaterial@Toshi@@QAE@XZ");
		CompareConstructors<FakeMesh>("??0TMesh@Toshi@@QAE@XZ");
		CompareConstructors<FakeShader>("??0TShader@Toshi@@QAE@XZ");
		CompareConstructors<FakeTexture>("??0TTextureResource@Toshi@@QAE@XZ");
		CompareConstructors<FakeIndexFactory>("??0TIndexFactoryResourceInterface@Toshi@@QAE@XZ");
		CompareConstructors<FakeIndexPool>("??0TIndexPoolResourceInterface@Toshi@@QAE@XZ");
		CompareConstructors<FakeVertexFactory>("??0TVertexFactoryResourceInterface@Toshi@@QAE@XZ");
		CompareConstructors<FakeVertexPool>("??0TVertexPoolResourceInterface@Toshi@@QAE@XZ");

		CompareClass("?m_sClass@TResource@Toshi@@2VTClass@2@A", TResource::m_sClass);
		CompareClass("?m_sClass@TNullResource@Toshi@@2VTClass@2@A", TNullResource::m_sClass);
		CompareClass("?m_sClass@TMaterial@Toshi@@2VTClass@2@A", TMaterial::m_sClass);
		CompareClass("?m_sClass@TMesh@Toshi@@2VTClass@2@A", TMesh::m_sClass);
		CompareClass("?m_sClass@TShader@Toshi@@2VTClass@2@A", TShader::m_sClass);
		CompareClass("?m_sClass@TTextureFactory@Toshi@@2VTClass@2@A", TTextureFactory::m_sClass);
		CompareClass("?m_sClass@TTextureResource@Toshi@@2VTClass@2@A", TTextureResource::m_sClass);
		CompareClass("?m_sClass@TIndexFactoryResourceInterface@Toshi@@2VTClass@2@A",
		             TIndexFactoryResourceInterface::m_sClass);
		CompareClass("?m_sClass@TIndexPoolResourceInterface@Toshi@@2VTClass@2@A",
		             TIndexPoolResourceInterface::m_sClass);
		CompareClass("?m_sClass@TVertexFactoryResourceInterface@Toshi@@2VTClass@2@A",
		             TVertexFactoryResourceInterface::m_sClass);
		CompareClass("?m_sClass@TVertexPoolResourceInterface@Toshi@@2VTClass@2@A",
		             TVertexPoolResourceInterface::m_sClass);
	}

	// The original members run on our objects, which have the same layout.
	TEST_CASE("pools")
	{
		const auto createFactory = OriginalRender<Method<bool, TVertexFactoryFormat*, unsigned short, unsigned int>>(
		    "?Create@TVertexFactoryResourceInterface@Toshi@@UAE_NPAVTVertexFactoryFormat@2@GI@Z");
		const auto createPool = OriginalRender<Method<bool, void*, unsigned int, unsigned int>>(
		    "?Create@TVertexPoolResourceInterface@Toshi@@MAE_NPAVTVertexFactoryResourceInterface@2@II@Z");
		const auto createIndexFactory = OriginalRender<Method<bool, unsigned short, unsigned int>>(
		    "?Create@TIndexFactoryResourceInterface@Toshi@@UAE_NGI@Z");
		const auto createIndexPool = OriginalRender<Method<bool, void*, unsigned int, unsigned int>>(
		    "?Create@TIndexPoolResourceInterface@Toshi@@MAE_NPAVTIndexFactoryResourceInterface@2@II@Z");
		TVertexFactoryFormat format;
		std::memset(&format, 0x5A, sizeof(format));
		FakeVertexFactory theirFactory, ourFactory;
		CHECK(createFactory(&theirFactory, &format, 0x1234, 0x56789) == ourFactory.Create(&format, 0x1234, 0x56789));
		CHECK(std::memcmp(theirFactory.GetVertexFormat(), ourFactory.GetVertexFormat(), sizeof(format)) == 0);
		CHECK(theirFactory.GetMaxStaticVertices() == ourFactory.GetMaxStaticVertices());
		CHECK(theirFactory.GetFlags() == ourFactory.GetFlags());
		FakeVertexPool theirPool, ourPool;
		CHECK(createPool(&theirPool, &ourFactory, 0x12345, 0x54321) == ourPool.Create(&ourFactory, 0x12345, 0x54321));
		CHECK(theirPool.GetMaxVertices() == ourPool.GetMaxVertices());
		CHECK(theirPool.GetFlags() == ourPool.GetFlags());
		CHECK(theirPool.GetFactory() == ourPool.GetFactory());

		FakeIndexFactory theirIndexFactory, ourIndexFactory;
		CHECK(createIndexFactory(&theirIndexFactory, 0x4321, 7) ==
		      static_cast<TIndexFactoryResourceInterface&>(ourIndexFactory).Create(0x4321, 7));
		CHECK(theirIndexFactory.GetMaxStaticIndices() == ourIndexFactory.GetMaxStaticIndices());
		CHECK(theirIndexFactory.GetFlags() == ourIndexFactory.GetFlags());
		FakeIndexPool theirIndexPool, ourIndexPool;
		CHECK(createIndexPool(&theirIndexPool, &ourIndexFactory, 0x12345, 0x54321) ==
		      ourIndexPool.Create(&ourIndexFactory, 0x12345, 0x54321));
		CHECK(theirIndexPool.GetMaxIndices() == ourIndexPool.GetMaxIndices());
		CHECK(theirIndexPool.GetFlags() == ourIndexPool.GetFlags());
	}

	TEST_CASE("texture factory")
	{
		using Entry = TTextureFactory::NameEntry;
		const auto hash =
		    OriginalRender<Method<unsigned int, const char*>>("?HashName@TTextureFactory@Toshi@@IAEIPBD@Z");
		const auto find = OriginalRender<Method<TTextureResource*, const char*>>(
		    "?FindTexture@TTextureFactory@Toshi@@QAEPAVTTextureResource@2@PBD@Z");
		const auto registerTexture = OriginalRender<Method<Entry*, const char*, TTextureResource*>>(
		    "?RegisterTexture@TTextureFactory@Toshi@@IAEPAVNameEntry@12@PBDPAVTTextureResource@2@@Z");
		const auto deregister = OriginalRender<Method<void, TTextureResource*>>(
		    "?DeregisterTexture@TTextureFactory@Toshi@@QAEXPAVTTextureResource@2@@Z");
		alignas(TTextureFactory) static unsigned char s_aFactory[sizeof(TTextureFactory)];
		OriginalRender<Method<void*>>("??0TTextureFactory@Toshi@@QAE@XZ")(s_aFactory);
		FakeTextureFactory ours;

		std::vector<std::string> names = {"",
		                                  "a",
		                                  "\xE4\xF6",
		                                  "Data\\Textures\\grass.tga",
		                                  std::string(49, 'q'),
		                                  std::string(50, 'q'),
		                                  std::string(200, '\xFF')};
		for (int i = 0; i < 40; ++i)
			names.push_back("tex" + std::to_string(i * 11) + (i % 3 == 0 ? ".TGA" : ".tga"));
		std::vector<std::unique_ptr<FakeTexture>> theirTextures, ourTextures;
		const auto index =
		    [](const std::vector<std::unique_ptr<FakeTexture>>& textures, const TTextureResource* texture)
		{
			int i = 0;
			for (const auto& candidate : textures)
			{
				if (candidate.get() == texture)
					return i;
				++i;
			}
			return -1;
		};
		const auto compareFind = [&]
		{
			for (const std::string& name : names)
				CHECK(index(theirTextures, find(s_aFactory, name.c_str())) ==
				      index(ourTextures, ours.FindTexture(name.c_str())));
		};
		for (int round = 0; round < 2; ++round)
		{
			for (const std::string& name : names)
			{
				CHECK(hash(s_aFactory, name.c_str()) == ours.HashName(name.c_str()));
				theirTextures.push_back(std::make_unique<FakeTexture>());
				ourTextures.push_back(std::make_unique<FakeTexture>());
				Entry* entry = registerTexture(s_aFactory, name.c_str(), theirTextures.back().get());
				CHECK(entry == theirTextures.back()->GetNameEntry());
				CHECK(std::string(entry->GetName()) ==
				      ours.RegisterTexture(name.c_str(), ourTextures.back().get())->GetName());
			}
			compareFind();
		}
		for (std::size_t i = 0; i < ourTextures.size(); i += 3)
		{
			deregister(s_aFactory, theirTextures[i].get());
			ours.DeregisterTexture(ourTextures[i].get());
		}
		compareFind();
		for (std::size_t i = 0; i < ourTextures.size(); ++i)
		{
			if (i % 3 != 0)
			{
				deregister(s_aFactory, theirTextures[i].get());
				ours.DeregisterTexture(ourTextures[i].get());
			}
			// The original leaves the texture's pointer to its deleted entry, which our destructor would use.
			std::memset(reinterpret_cast<unsigned char*>(theirTextures[i].get()) + 0x38, 0, 4);
		}
		OriginalRender<Method<void>>("??1TTextureFactory@Toshi@@UAE@XZ")(s_aFactory);
	}
}

#endif // JPOG_HAS_ORIGINAL_MODULES
