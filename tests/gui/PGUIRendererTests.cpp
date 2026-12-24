#include "pguirenderer/PGUITRDisplayContext.h"
#include "pguirenderer/PGUITRFontFactory.h"
#include "pguirenderer/PGUITRRenderObject.h"
#include "render/GameFiles.h"
#include "render/SceneFixtures.h"
#include "support/ImportOverride.h"
#include "toshi/gui/TGUIFont.h"
#include "toshi/gui/TGUIFormattedText.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"

#include <array>
#include <cstdio>
#include <cstring>
#include <doctest/doctest.h>
#include <memory>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

using namespace jpog::test;
using namespace Toshi;

namespace
{

template <class T> void Write(void* object, std::size_t offset, const T& value)
{
	std::memcpy(static_cast<unsigned char*>(object) + offset, &value, sizeof(T));
}

template <class T> T Read(const void* object, std::size_t offset)
{
	T value;
	std::memcpy(&value, static_cast<const unsigned char*>(object) + offset, sizeof(T));
	return value;
}

template <typename Fn> Fn OriginalGui(const char* mangledName)
{
	const Fn fn = OriginalModule::TGuiInterface().Get<Fn>(mangledName);
	REQUIRE_MESSAGE(fn != nullptr, "export not found: " << doctest::String(mangledName));
	return fn;
}

template <typename Fn> Fn OriginalRenderer(const char* mangledName)
{
	const Fn fn = OriginalModule::PGUIRenderer().Get<Fn>(mangledName);
	REQUIRE_MESSAGE(fn != nullptr, "export not found: " << doctest::String(mangledName));
	return fn;
}

} // namespace

// Until our own TGuiInterface has these classes. Only the painting is not the original's.
namespace Toshi
{

TGUIFontGlyph* TGUIFont::GetGlyph(unsigned short character) const
{
	return OriginalGui<Method<TGUIFontGlyph*, unsigned short>>("?GetGlyph@TGUIFont@Toshi@@QBEPAVTGUIFontGlyph@2@G@Z")(
	    this, character);
}

bool TGUIFont::IsCharacterDefined(unsigned short character) const
{
	return OriginalGui<Method<bool, unsigned short>>("?IsCharacterDefined@TGUIFont@Toshi@@QBE_NG@Z")(this, character);
}

int TGUIFont::GetFontHeight() const
{
	return OriginalGui<Method<int>>("?GetFontHeight@TGUIFont@Toshi@@QBEHXZ")(this);
}

int TGUIFont::GetSpacing() const
{
	return OriginalGui<Method<int>>("?GetSpacing@TGUIFont@Toshi@@QBEHXZ")(this);
}

int TGUIWidget::GetWidth() const
{
	return OriginalGui<Method<int>>("?GetWidth@TGUIWidget@Toshi@@QBEHXZ")(this);
}

int TGUIWidget::GetHeight() const
{
	return OriginalGui<Method<int>>("?GetHeight@TGUIWidget@Toshi@@QBEHXZ")(this);
}

TGUIDisplayContext* TGUIScreen::GetDisplayContext() const
{
	return OriginalGui<Method<TGUIDisplayContext*>>(
	    "?GetDisplayContext@TGUIScreen@Toshi@@QBEPAVTGUIDisplayContext@2@XZ")(this);
}

void TGUIScreen::RestartPaint()
{
	s_aLog.push_back("paint");
}

void TGUIScreen::ContinuePaint()
{
	if (Read<void*>(this, 0x134) != nullptr)
		s_aLog.push_back("continue painting");
}

} // namespace Toshi

namespace
{

bool PGUIRendererMissing()
{
	return !OriginalModule::PGUIRenderer().IsLoaded();
}

class LogSpriteMaterial : public FakeSpriteMaterial
{
public:
	TClass& GetClass() const override { return GetFakeClass(); }
	static TClass& GetFakeClass()
	{
		// The name that the texture factory looks for.
		static FakeClass<LogSpriteMaterial> s_oClass("TSpriteMaterialHAL", TMaterial::m_sClass);
		return s_oClass;
	}
	void OnDestroy() override
	{
		s_aLog.push_back("material destroyed");
		FakeSpriteMaterial::OnDestroy();
	}
};

const TClass* TSTDCALL FindOurClass(const char* name, const TClass* parent)
{
	return TClass::Find(name, parent);
}

template <class... Values> void LogValues(const char* what, const Values&... values)
{
	std::string line = what;
	const auto add = [&line](const auto& value)
	{
		char text[32];
		std::snprintf(text, sizeof(text), " %a", static_cast<double>(value));
		line += text;
	};
	(add(values), ...);
	s_aLog.push_back(line);
}

class LogSpriteShader : public FakeSpriteShader
{
public:
	TSpriteMaterial* CreateMaterial(const char* name) override
	{
		return CreateFakeMaterial(LogSpriteMaterial::GetFakeClass(), name);
	}
	void SetMaterial(TSpriteMaterial* material) override
	{
		if (material == nullptr || material->m_pTexture == nullptr)
			s_aLog.push_back(material == nullptr ? "material none" : "material without texture");
		else
			LogValues("material", material->m_pTexture->GetWidth(), material->m_pTexture->GetHeight());
	}
	void SetColour(const TGUIColour& colour) override { LogBits("colour ", colour); }
	void SetColourScale(const TVector4& scale) override { LogValues("scale", scale.x, scale.y, scale.z, scale.w); }
	void SetColourOffset(const TVector4& offset) override
	{
		LogValues("offset", offset.x, offset.y, offset.z, offset.w);
	}
	void SetTransform(const TMatrix44& transform) override { LogBits("transform ", transform); }
	void RenderTexturedTriangle(float x0, float y0, float x1, float y1, float x2, float y2, float z, float u0, float v0,
	                            float u1, float v1, float u2, float v2) override
	{
		LogValues("triangle", x0, y0, x1, y1, x2, y2, z, u0, v0, u1, v1, u2, v2);
	}
	void RenderTexturedRectangle(float x0, float y0, float x1, float y1, float z, float u0, float v0, float u1,
	                             float v1) override
	{
		LogValues("rectangle", x0, y0, x1, y1, z, u0, v0, u1, v1);
	}
	void RenderLine(const TVector2& from, const TVector2& to, float z) override
	{
		LogValues("line", from.x, from.y, to.x, to.y, z);
	}
	void RenderOutline(const TVector2& from, const TVector2& to, float z) override
	{
		LogValues("outline", from.x, from.y, to.x, to.y, z);
	}
	void RenderFilledRectangle(const TVector2& from, const TVector2& to, float z) override
	{
		LogValues("filled", from.x, from.y, to.x, to.y, z);
	}
	void BeginMeshGeneration() override { s_aLog.push_back("begin"); }
	void EndMeshGeneration() override { s_aLog.push_back("end"); }
};
FakeClass<LogSpriteShader> s_oLogShaderClass("TLogSpriteShader", TShader::m_sClass);

class LogTexture : public FakeTexture
{
public:
	void OnDestroy() override
	{
		s_aLog.push_back("texture destroyed " + std::to_string(m_iWidth));
		FakeTexture::OnDestroy();
	}
};
FakeClass<LogTexture> s_oLogTextureClass("TLogTexture", TTextureResource::m_sClass);

class LogContext : public SceneContext
{
public:
	using SceneContext::SceneContext;
	void SetModelViewMatrix(const TMatrix44& matrix) override
	{
		LogBits("model-view ", matrix);
		SceneContext::SetModelViewMatrix(matrix);
	}
};

// A renderer with the logging sprite shader, as the original DLL's or ours.
class GuiTestRenderer : public SceneRenderer
{
public:
	explicit GuiTestRenderer(bool original) : m_bOriginal(original), m_oContext(*this)
	{
		IncRefCount(nullptr); // so that nothing deletes it
		SetOriginalInterface(this);
		REQUIRE(CreateSystemResources());
		TResource* shaders = GetSystemResource(SYSRESOURCE_SHADERS);
		auto* shader = static_cast<TSpriteShader*>(CreateResource(&s_oLogShaderClass, "SHSPRITE", shaders));
		CreateMaterialLibraryManager();
		GetMaterialLibraryManager()->SetShader(4, shader);
		SetCurrentRenderContext(&m_oContext);
	}
	~GuiTestRenderer() override
	{
		SetCurrentRenderContext(nullptr);
		DestroyMaterialLibraryManager();
		SetOriginalInterface(nullptr);
	}

	TTextureResource* CreateTexture(int width, int height)
	{
		auto* texture = static_cast<FakeTexture*>(CreateResource(&s_oLogTextureClass, nullptr, nullptr));
		texture->m_iWidth = width;
		texture->m_iHeight = height;
		return texture;
	}

private:
	void SetOriginalInterface(TRenderInterface* renderer) const
	{
		if (m_bOriginal)
			*OriginalRender<TRenderInterface**>("?s_Interface@TRenderInterface@Toshi@@0PAV12@A") = renderer;
	}

	bool m_bOriginal;
	LogContext m_oContext;
};

// Calls a function of the original DLLs, or the same one of ours.
class GuiSide
{
public:
	explicit GuiSide(bool original) : m_bOriginal(original) {}

	template <class Class, class Result, class... Parameters, class... Arguments>
	Result Call(Result (Class::*ours)(Parameters...), const char* theirs, std::type_identity_t<Class>* object,
	            Arguments&&... arguments) const
	{
		if (m_bOriginal)
			return Find<Method<Result, Parameters...>>(theirs)(object, std::forward<Arguments>(arguments)...);
		return (object->*ours)(std::forward<Arguments>(arguments)...);
	}
	template <class Class, class Result, class... Parameters, class... Arguments>
	Result Call(Result (Class::*ours)(Parameters...) const, const char* theirs, std::type_identity_t<Class>* object,
	            Arguments&&... arguments) const
	{
		if (m_bOriginal)
			return Find<Method<Result, Parameters...>>(theirs)(object, std::forward<Arguments>(arguments)...);
		return (object->*ours)(std::forward<Arguments>(arguments)...);
	}

	template <class Class> const TClass* GetClass(const char* name) const
	{
		return m_bOriginal
		           ? OriginalRenderer<const TClass*>((std::string("?m_sClass@") + name + "@@2VTClass@Toshi@@A").c_str())
		           : &Class::m_sClass;
	}
	template <class Class> Class* Create(const char* name) const
	{
		return static_cast<Class*>(GetClass<Class>(name)->CreateObject());
	}

	bool IsOriginal() const { return m_bOriginal; }

private:
	template <typename Fn> static Fn Find(const char* name)
	{
		const Fn fn = OriginalModule::PGUIRenderer().Get<Fn>(name);
		return fn != nullptr ? fn : OriginalGui<Fn>(name);
	}

	bool m_bOriginal;
};

// The display context with its factories. The original's texture factory looks for our class of materials.
class TestGui
{
public:
	explicit TestGui(bool original) : m_oSide(original), m_oRenderer(original)
	{
		if (original)
			m_oFindClass.emplace(GetModuleHandleW(L"PGUIRenderer.dll"), "?Find@TClass@Toshi@@SGPBV12@PBDPBV12@@Z",
			                     reinterpret_cast<void*>(&FindOurClass));
		m_pContext = m_oSide.Create<PGUITRDisplayContext>("PGUITRDisplayContext"); // looks for the class
		s_aLog.clear();
		using Create = void (PGUITRDisplayContext::*)(TManagedPtr<TRenderInterface>);
		if (original)
		{
			// The function drops the reference of its parameter.
			m_oRenderer.IncRefCount(nullptr);
			OriginalRenderer<Method<void, TRenderInterface*>>(
			    "?Create@PGUITRDisplayContext@@QAEXV?$TManagedPtr@VTRenderInterface@Toshi@@@Toshi@@@Z")(m_pContext,
			                                                                                            &m_oRenderer);
		}
		else
			(m_pContext->*static_cast<Create>(&PGUITRDisplayContext::Create))(
			    TManagedPtr<TRenderInterface>(&m_oRenderer));
	}
	~TestGui() { m_pContext->Delete(); }

	const GuiSide& GetSide() const { return m_oSide; }
	GuiTestRenderer& GetRenderer() { return m_oRenderer; }
	PGUITRDisplayContext& GetContext() { return *m_pContext; }
	PGUITRTextureFactory* GetTextures()
	{
		return m_oSide.Call(&PGUITRDisplayContext::GetTextureFactory,
		                    "?GetTextureFactory@PGUITRDisplayContext@@QAEPAVPGUITRTextureFactory@@XZ", m_pContext);
	}
	PGUITRFontFactory* GetFonts()
	{
		return m_oSide.Call(&PGUITRDisplayContext::GetFontFactory,
		                    "?GetFontFactory@PGUITRDisplayContext@@QAEPAVPGUITRFontFactory@@XZ", m_pContext);
	}
	short AddTexture(int width, int height)
	{
		using Get = short (PGUITRTextureFactory::*)(TTextureResource*);
		return m_oSide.Call(static_cast<Get>(&PGUITRTextureFactory::GetTextureID),
		                    "?GetTextureID@PGUITRTextureFactory@@QAEFPAVTTextureResource@Toshi@@@Z", GetTextures(),
		                    m_oRenderer.CreateTexture(width, height));
	}

private:
	GuiSide m_oSide;
	std::optional<ImportOverride> m_oFindClass;
	GuiTestRenderer m_oRenderer;
	PGUITRDisplayContext* m_pContext;
};

// As much of a font as the original needs to find its glyphs.
class TestFont
{
public:
	TestFont(InputGenerator& random, const std::vector<short>& textures, int id)
	{
		const int count = random.NextInt(1, 40);
		m_aNodes.reserve(static_cast<std::size_t>(count) + 1);
		for (int i = 0; i < count; ++i)
			Add(random, textures, static_cast<unsigned short>(u'A' + random.NextInt(0, 60)));
		if (random.NextInt(0, 1) == 0)
			Add(random, textures, 0x2400);
		Write(m_aFont.data(), 0x18, id);
		Write(m_aFont.data(), 0x40, NUM_LISTS);
		Write(m_aFont.data(), 0x44, m_aLists.data());
		Write(m_aFont.data(), 0x48, random.NextInt(5, 60));
		Write(m_aFont.data(), 0x4C, random.NextInt(-2, 5));
	}
	const TGUIFont* Get() const { return reinterpret_cast<const TGUIFont*>(m_aFont.data()); }

private:
	static constexpr int NUM_LISTS = 17;
	struct Node
	{
		unsigned short uiCharacter;
		TGUIFontGlyph* pGlyph;
		Node* pNext;
	};

	void Add(InputGenerator& random, const std::vector<short>& textures, unsigned short character)
	{
		const short texture =
		    textures[static_cast<std::size_t>(random.NextInt(0, static_cast<int>(textures.size()) - 1))];
		int values[4];
		for (int& value : values)
			value = random.NextInt(0, 200);
		m_aGlyphs.push_back(std::make_unique<TGUIFontGlyph>(
		    texture, TPCString(), values[0], values[1], values[2], values[3], character,
		    static_cast<short>(random.NextInt(-10, 10)), static_cast<short>(random.NextInt(-3, 3)),
		    static_cast<short>(random.NextInt(-3, 3))));
		Node*& first = m_aLists[character % NUM_LISTS];
		m_aNodes.push_back({character, m_aGlyphs.back().get(), first});
		first = &m_aNodes.back();
	}

	alignas(4) std::array<unsigned char, 0x50> m_aFont = {};
	std::array<Node*, NUM_LISTS> m_aLists = {};
	std::vector<Node> m_aNodes;
	std::vector<std::unique_ptr<TGUIFontGlyph>> m_aGlyphs;
};

TWString RandomText(InputGenerator& random)
{
	TWString text;
	const int length = random.NextInt(0, 12);
	for (int i = 0; i < length; ++i)
	{
		const int kind = random.NextInt(0, 9);
		const auto character = static_cast<unsigned short>(kind == 0   ? u'\n'
		                                                   : kind == 1 ? u'\r'
		                                                               : u'A' + random.NextInt(0, 70));
		const unsigned short string[] = {character, 0};
		text += string;
	}
	return text;
}

TGUIRectangle RandomRectangle(InputGenerator& random, int size)
{
	TGUIRectangle rectangle;
	rectangle.iX = random.NextInt(-size, size);
	rectangle.iY = random.NextInt(-size, size);
	rectangle.iWidth = random.NextInt(0, size);
	rectangle.iHeight = random.NextInt(0, size);
	return rectangle;
}

std::vector<std::string> Draw(bool original, unsigned int seed)
{
	const GamePrecisionScope precision;
	InputGenerator random(seed);
	TestGui gui(original);
	const GuiSide& side = gui.GetSide();
	TGUIDisplayContext& context = gui.GetContext(); // the virtual functions are the right side's
	std::vector<short> textures;
	for (int i = 0; i < 3; ++i)
		textures.push_back(gui.AddTexture(1 << random.NextInt(3, 10), 1 << random.NextInt(3, 10)));
	const TestFont font(random, textures, gui.GetFonts()->GetFontID(TPCString()));
	TLocale locale;
	side.Call(&PGUITRDisplayContext::SetScaleX, "?SetScaleX@PGUITRDisplayContext@@QAEXM@Z", &gui.GetContext(),
	          random.NextFloat(0.5f, 2.0f));
	side.Call(&PGUITRDisplayContext::SetScaleY, "?SetScaleY@PGUITRDisplayContext@@QAEXM@Z", &gui.GetContext(),
	          random.NextFloat(0.5f, 2.0f));

	context.BeginScene();
	int transforms = 0;
	int colours = 0;
	for (int i = 0; i < 60; ++i)
	{
		const TGUIColour colour(random.NextU32(), TGUIColour::FORMAT_ARGB);
		const TGUIRectangle rectangle = RandomRectangle(random, 600);
		const int right = rectangle.iX + rectangle.iWidth;
		const int bottom = rectangle.iY + rectangle.iHeight;
		const short texture = textures[static_cast<std::size_t>(random.NextInt(0, 2))];
		TGUITextureSection section(texture, TPCString(), random.NextInt(0, 100), random.NextInt(0, 100),
		                           random.NextInt(1, 200), random.NextInt(1, 200), 0, false, random.NextInt(0, 3) == 0,
		                           random.NextInt(0, 3) == 0);
		const int operation = random.NextInt(0, 17);
		s_aLog.push_back("operation " + std::to_string(operation));
		switch (operation)
		{
		case 0:
			context.PushClip(rectangle.iX, rectangle.iY, rectangle.iWidth, rectangle.iHeight);
			break;
		case 1:
			context.PopClip();
			break;
		case 2:
			if (transforms++ < 31)
				context.PushRotation(random.NextFloat(-7.0f, 7.0f));
			break;
		case 3:
			if (transforms++ < 31)
				context.PushRotation(random.NextFloat(-7.0f, 7.0f), rectangle.iX, rectangle.iY);
			break;
		case 4:
			if (transforms++ < 31)
				context.PushScale(random.NextFloat(0.1f, 3.0f), random.NextFloat(0.1f, 3.0f));
			break;
		case 5:
			context.PopTransform();
			break;
		case 6:
			if (colours++ < 15)
				context.PushModulateColour(colour);
			else
				context.PopModulateColour();
			break;
		case 7:
			if (colours++ < 15)
				context.PushAdditiveColour(colour);
			else
				context.PopAdditiveColour();
			break;
		case 8:
			context.DrawLine(rectangle.iX, rectangle.iY, right, bottom, colour);
			break;
		case 9:
			side.Call(static_cast<void (TGUIDisplayContext::*)(const TGUIRectangle&, const TGUIColour&)>(
			              &TGUIDisplayContext::DrawFilledRectangle),
			          "?DrawFilledRectangle@TGUIDisplayContext@Toshi@@QAEXABVTGUIRectangle@2@ABVTGUIColour@2@@Z",
			          &context, rectangle, colour);
			break;
		case 10:
			side.Call(static_cast<void (TGUIDisplayContext::*)(int, int, int, int, const TGUIColour&)>(
			              &TGUIDisplayContext::DrawOutlineRectangle),
			          "?DrawOutlineRectangle@TGUIDisplayContext@Toshi@@QAEXHHHHABVTGUIColour@2@@Z", &context,
			          rectangle.iX, rectangle.iY, right, bottom, colour);
			break;
		case 11:
		{
			TGUIRectangle target = rectangle;
			// Whole pictures are another function.
			if (random.NextInt(0, 2) == 0)
				target.iWidth = section.GetWidth() * random.NextInt(0, 6);
			if (random.NextInt(0, 2) == 0)
				target.iHeight = section.GetHeight() * random.NextInt(0, 6);
			const auto alignX = static_cast<TGUIAlignment>(random.NextInt(0, 3));
			const auto alignY = static_cast<TGUIAlignment>(random.NextInt(0, 3));
			side.Call(static_cast<void (TGUIDisplayContext::*)(const TGUITextureSection*, const TGUIColour&,
			                                                   const TGUIRectangle*, TGUIAlignment, TGUIAlignment)>(
			              &TGUIDisplayContext::DrawTextureSection),
			          "?DrawTextureSection@TGUIDisplayContext@Toshi@@QAEXPBVTGUITextureSection@2@ABVTGUIColour@2@"
			          "PBVTGUIRectangle@2@W4TGUIAlignment@2@3@Z",
			          &context, &section, colour, &target, alignX, alignY);
			break;
		}
		case 12:
		{
			const float start = random.NextFloat(-4.0f, 7.0f);
			const float end = random.NextFloat(-4.0f, 7.0f);
			context.DrawTexturePie(&section, colour, rectangle.iX, rectangle.iY, start, end);
			break;
		}
		case 13:
			context.DrawLabel(&rectangle, font.Get(), colour, RandomText(random), false);
			break;
		case 14:
			context.DrawLabel(&rectangle, font.Get(), colour,
			                  random.NextInt(0, 3) == 0 ? TLString() : locale.GetTemporary(RandomText(random)));
			break;
		case 15:
		{
			const TGUIRectangle offset = RandomRectangle(random, 10);
			context.DrawLabel(&rectangle, font.Get(), colour, locale.GetTemporary(RandomText(random)), &offset);
			break;
		}
		case 16:
		{
			TWStringPool pool; // outlives its strings
			TGUIFormattedText text(false);
			for (int line = random.NextInt(0, 3); line > 0; --line)
			{
				text.GetSegments().InsertTail(new TGUIFormattedText::Segment(
				    static_cast<unsigned short>(random.NextInt(0, 500)),
				    static_cast<unsigned short>(random.NextInt(0, 50)), colour, font.Get(),
				    pool.Get(RandomText(random)), static_cast<TGUIAlignment>(random.NextInt(0, 2))));
			}
			context.DrawFormattedText(text, rectangle.iX, rectangle.iY, rectangle.iWidth, rectangle.iHeight);
			break;
		}
		default:
			side.Call(&TGUIDisplayContext::SetCurrentTime, "?SetCurrentTime@TGUIDisplayContext@Toshi@@QAEXM@Z",
			          &context, random.NextFloat(0.0f, 100.0f));
			side.Call(&TGUIDisplayContext::SetTimeOffset, "?SetTimeOffset@TGUIDisplayContext@Toshi@@QAEXM@Z", &context,
			          random.NextFloat(0.0f, 100.0f));
			LogBits("time ", side.Call(&TGUIDisplayContext::GetCurrentTime,
			                           "?GetCurrentTime@TGUIDisplayContext@Toshi@@QBEMXZ", &context));
		}
	}
	context.EndScene();
	context.BeginScene();
	context.EndScene();
	PGUITRDisplayContext& renderer = gui.GetContext();
	LogValues("depths", renderer.GetBackDepth(), renderer.GetFrontDepth(), renderer.GetDepthIncrement());
	return s_aLog;
}

} // namespace

TEST_SUITE("PGUITRDisplayContext differential" * doctest::skip(PGUIRendererMissing()))
{
	TEST_CASE("drawing")
	{
		for (unsigned int seed = 1; seed <= 150; ++seed)
		{
			INFO("seed ", seed);
			const std::vector<std::string> original = Draw(true, seed);
			const std::vector<std::string> ours = Draw(false, seed);
			std::string operation;
			for (std::size_t i = 0; i < original.size() && i < ours.size(); ++i)
			{
				if (original[i].starts_with("operation"))
					operation = original[i];
				INFO(operation, " line ", i);
				REQUIRE(original[i] == ours[i]);
			}
			REQUIRE(original.size() == ours.size());
			REQUIRE(original.size() > 50);
		}
	}
}

namespace
{

void AppendText(Bytes& bytes, const std::string& text)
{
	bytes.insert(bytes.end(), text.begin(), text.end());
}

// A library with one 2 x 1 texture and the sprite materials "cursor" and "arrow".
Bytes MakeSpriteLibrary()
{
	Bytes bytes;
	AppendText(bytes, "TML1");
	for (const unsigned int value : {0u, 1u, 0u, 4u}) // the texture's index and size
		Append(bytes, value);
	for (const int value : {0, 0, 0, 0, 2, 2, 1, 0, 0, 0}) // format 2, 2 x 1
		Append(bytes, static_cast<unsigned short>(value));
	Append(bytes, 0x12345678u);
	Append(bytes, 2u);
	for (std::string name : {"cursor", "arrow"})
	{
		name.resize(32);
		AppendText(bytes, name);
	}
	for (int i = 0; i < 2; ++i)
	{
		for (const unsigned int value : {0u, 0x00014000u, 0u})
			Append(bytes, value);
	}
	return bytes;
}

Bytes MakePPM(InputGenerator& random, char kind, int width, int height, bool twoAlphas)
{
	Bytes bytes;
	AppendText(bytes, std::string("P") + kind + (random.NextInt(0, 1) == 0 ? "\n" : "\n# comment\n# another\n") +
	                      std::to_string(width) + " " + std::to_string(height) + "\n255\n");
	const int channels = kind == '5' ? 1 : kind == '6' ? 3 : 4;
	for (int i = 0; i < width * height * channels; ++i)
	{
		const bool isAlpha = channels != 3 && i % channels == channels - 1;
		bytes.push_back(
		    static_cast<unsigned char>(isAlpha && twoAlphas ? random.NextInt(0, 1) * 255 : random.NextInt(0, 255)));
	}
	return bytes;
}

std::vector<std::string> UseTextures(bool original, unsigned int seed)
{
	const TemporaryFolder folder(original ? "jpog_gui_original" : "jpog_gui_ours");
	folder.Write("sprites.tml", MakeSpriteLibrary());
	const LocalFiles files(folder.Get());
	InputGenerator random(seed);
	TestGui gui(original);
	const GuiSide& side = gui.GetSide();
	PGUITRTextureFactory* textures = gui.GetTextures();
	TMaterialLibraryManager& libraries = *gui.GetRenderer().GetMaterialLibraryManager();
	TCStringPool pool;
	const TPCString names[] = {pool.Get("cursor"), pool.Get("arrow"), pool.Get("nothing"), pool.Get("Cursor")};
	unsigned int library = libraries.LoadMaterialLibrary("local:sprites.tml");
	REQUIRE(library != 0xFFFFFFFF);
	using Texture = PGUITRTextureFactory::Texture;
	const auto log = [](const char* what, int value) { s_aLog.push_back(what + (" " + std::to_string(value))); };
	const auto getCount = [&]
	{
		return side.Call(&PGUITRTextureFactory::GetTextureCount, "?GetTextureCount@PGUITRTextureFactory@@QBEHXZ",
		                 textures);
	};

	for (int i = 0; i < 80; ++i)
	{
		const int operation = random.NextInt(0, 9);
		const TPCString& name = names[random.NextInt(0, 3)];
		const auto id = static_cast<short>(random.NextInt(0, getCount() > 0 ? getCount() - 1 : 0));
		const bool isValid = textures->IsTextureIDValid(id);
		const auto flag = static_cast<TGUITextureFactory::TextureFlag>(1 << random.NextInt(0, 3));
		log("operation", operation);
		switch (operation)
		{
		case 0:
			log("get", static_cast<TGUITextureFactory*>(textures)->GetTextureID(name));
			break;
		case 1:
			log("reserve", textures->ReserveTextureID(name));
			break;
		case 2:
			log("find", textures->FindTextureID(name));
			break;
		case 3:
			log("add", gui.AddTexture(random.NextInt(1, 500), random.NextInt(1, 500)));
			break;
		case 4:
			// The original crashes without a material.
			if (isValid && textures->GetTextureName(id).IsEmpty())
				side.Call(&PGUITRTextureFactory::ReplaceTexture,
				          "?ReplaceTexture@PGUITRTextureFactory@@QAEXFPAVTTextureResource@Toshi@@@Z", textures, id,
				          gui.GetRenderer().CreateTexture(random.NextInt(1, 500), random.NextInt(1, 500)));
			break;
		case 5:
			if (isValid)
				side.Call(&PGUITRTextureFactory::DestroyTexture, "?DestroyTexture@PGUITRTextureFactory@@QAEXF@Z",
				          textures, id);
			break;
		case 6:
			side.Call(&PGUITRTextureFactory::ResolveMaterials, "?ResolveMaterials@PGUITRTextureFactory@@QAEXXZ",
			          textures);
			break;
		case 7:
			if (library != 0xFFFFFFFF)
			{
				libraries.UnloadMaterialLibrary(library);
				library = 0xFFFFFFFF;
			}
			else
				library = libraries.LoadMaterialLibrary("local:sprites.tml");
			side.Call(&PGUITRTextureFactory::ResolveMaterials, "?ResolveMaterials@PGUITRTextureFactory@@QAEXXZ",
			          textures);
			break;
		case 8:
			if (isValid)
			{
				textures->SetTextureFlag(id, static_cast<TGUITextureFactory::TextureFlag>(15), true);
				log("flag", textures->GetTextureFlag(id, flag));
			}
			break;
		default:
			if (getCount() > 0)
			{
				using Get = Texture* (PGUITRTextureFactory::*)(const TPCString&);
				Texture* texture = side.Call(static_cast<Get>(&PGUITRTextureFactory::GetTexture),
				                             "?GetTexture@PGUITRTextureFactory@@QAEPAVTexture@1@ABVTPCString@Toshi@@@Z",
				                             textures, name);
				log("width", side.Call(&Texture::GetWidth, "?GetWidth@Texture@PGUITRTextureFactory@@QAEHXZ", texture));
				log("material",
				    side.Call(&Texture::IsValidated, "?IsValidated@Texture@PGUITRTextureFactory@@QAE_NXZ", texture));
			}
		}
		std::string line = "textures";
		for (short k = textures->GetFirstTextureID(); k != -1 && getCount() > 0; k = textures->GetNextTextureID(k))
		{
			line += " ";
			if (textures->IsTextureIDValid(k))
				line += textures->GetTextureName(k)->GetString(0) + std::to_string(textures->GetTextureWidth(k)) + "x" +
				        std::to_string(textures->GetTextureHeight(k));
			else
				line += "none";
		}
		s_aLog.push_back(line);
	}
	return s_aLog;
}

std::vector<std::string> ReadImages(bool original, unsigned int seed)
{
	InputGenerator random(seed);
	TestGui gui(original);
	const auto read = [&](Bytes bytes)
	{
		int width = -1;
		int height = -1;
		TTextureResource* texture = gui.GetSide().Call(
		    &PGUITRTextureFactory::ReadPPM, "?ReadPPM@PGUITRTextureFactory@@QAEPAVTTextureResource@Toshi@@PAEHAAH1@Z",
		    gui.GetTextures(), bytes.data(), static_cast<int>(bytes.size()), width, height);
		s_aLog.push_back((texture != nullptr ? "read " : "failed ") + std::to_string(width) + " " +
		                 std::to_string(height));
		if (texture != nullptr)
			LogValues("address mode", static_cast<int>(texture->GetAddressMode()));
	};
	for (int i = 0; i < 40; ++i)
	{
		const char kind = static_cast<char>(random.NextInt('4', '8'));
		// The original reads beyond a grey picture with half transparent pixels.
		const bool twoAlphas = kind == '5' || random.NextInt(0, 1) == 0;
		const int width = 1 << random.NextInt(0, 5);
		const int height = 1 << random.NextInt(0, 5);
		Bytes bytes = MakePPM(random, kind, width, height, twoAlphas);
		if (random.NextInt(0, 4) == 0)
			bytes.pop_back();
		read(bytes);
	}
	for (const int size : {3, 6, 7, 33})
	{
		read(MakePPM(random, '6', size, 4, true));
		read(MakePPM(random, '6', 4, size, true));
	}
	return s_aLog;
}

// Ours with its protected functions.
class OpenTextureFactory : public PGUITRTextureFactory
{
public:
	using PGUITRTextureFactory::QuantisePalette256;
	using PGUITRTextureFactory::QuantiseRGBA16;
};

// As much of a screen as the render object needs.
class TestScreen
{
public:
	TestScreen(TGUIDisplayContext* context, short width, short height, bool isPaintPaused)
	{
		Write(m_aScreen.data(), 0x70, width);
		Write(m_aScreen.data(), 0x72, height);
		Write(m_aScreen.data(), 0xC0, context);
		Write(m_aScreen.data(), 0x134, isPaintPaused ? this : nullptr);
	}
	TGUIScreen* Get() { return reinterpret_cast<TGUIScreen*>(m_aScreen.data()); }

private:
	alignas(4) std::array<unsigned char, sizeof(TGUIScreen)> m_aScreen = {};
};

// The original's painting, which the test doesn't need.
void __fastcall LogPaint(void*, void*, TGUIWidget* widget)
{
	s_aLog.push_back(widget == nullptr ? "paint" : "continue painting");
}

std::vector<std::string> Paint(bool original, unsigned int seed)
{
	const GamePrecisionScope precision;
	const ImportOverride paint(GetModuleHandleW(L"PGUIRenderer.dll"), "?Paint@TGUIScreen@Toshi@@IAEXPAVTGUIWidget@2@@Z",
	                           reinterpret_cast<void*>(&LogPaint));
	InputGenerator random(seed);
	TestGui gui(original);
	const GuiSide& side = gui.GetSide();
	GuiTestRenderer& renderer = gui.GetRenderer();
	auto* scene = static_cast<TScene*>(renderer.CreateResource(&TScene::m_sClass, "scene", nullptr));
	scene->Create();
	TViewport* viewports[] = {scene->CreateViewport("a", nullptr, false), scene->CreateViewport("b", nullptr, false)};
	for (TViewport* viewport : viewports)
	{
		viewport->SetWidth(random.NextFloat(100.0f, 2000.0f));
		viewport->SetHeight(random.NextFloat(100.0f, 2000.0f));
	}
	TestScreen screens[] = {{&gui.GetContext(), 640, 480, false}, {&gui.GetContext(), 1024, 768, true}};
	PGUITRRenderObject* objects[2];
	for (int i = 0; i < 2; ++i)
	{
		const TClass* type = side.GetClass<PGUITRRenderObject>("PGUITRRenderObject");
		objects[i] = static_cast<PGUITRRenderObject*>(renderer.CreateResource(type, "painter", viewports[0]));
		CHECK(static_cast<PGUITRRenderObject*>(objects[i])->Create(i));
		CHECK(side.Call(&PGUITRRenderObject::GetRenderOrder, "?GetRenderOrder@PGUITRRenderObject@@QBEHXZ",
		                objects[i]) == i);
	}
	s_aLog.clear();
	for (int i = 0; i < 20; ++i)
	{
		PGUITRRenderObject* object = objects[random.NextInt(0, 1)];
		if (random.NextInt(0, 1) == 0)
		{
			const int choice = random.NextInt(0, 2);
			TViewport* viewport = choice == 2 ? nullptr : viewports[choice];
			CHECK(side.Call(&PGUITRRenderObject::SetViewport,
			                "?SetViewport@PGUITRRenderObject@@QAEPAVTViewport@Toshi@@PAV23@@Z", object,
			                viewport) == viewport);
			CHECK(side.Call(&PGUITRRenderObject::GetViewport,
			                "?GetViewport@PGUITRRenderObject@@QBEPAVTViewport@Toshi@@XZ", object) == viewport);
		}
		else
		{
			const int choice = random.NextInt(0, 2);
			TGUIScreen* screen = choice == 2 ? nullptr : screens[choice].Get();
			TGUIScreen* old = side.Call(&PGUITRRenderObject::GetScreen,
			                            "?GetScreen@PGUITRRenderObject@@QAEPAVTGUIScreen@Toshi@@XZ", object);
			CHECK(side.Call(&PGUITRRenderObject::SetScreen,
			                "?SetScreen@PGUITRRenderObject@@QAEPAVTGUIScreen@Toshi@@PAV23@@Z", object, screen) == old);
		}
		LogValues(
		    "scale",
		    side.Call(&PGUITRDisplayContext::GetScaleX, "?GetScaleX@PGUITRDisplayContext@@QBEMXZ", &gui.GetContext()),
		    side.Call(&PGUITRDisplayContext::GetScaleY, "?GetScaleY@PGUITRDisplayContext@@QBEMXZ", &gui.GetContext()));
		for (TViewport* viewport : viewports)
		{
			TViewport::UpdateEvent update{};
			TViewport::BeginRenderEvent begin{};
			TViewport::RenderEvent render(*scene);
			TViewport::EndRenderEvent end{};
			viewport->GetUpdateEmitter().Throw(&update);
			viewport->GetBeginRenderEmitter().Throw(&begin);
			viewport->GetRenderEmitter().Throw(&render);
			viewport->GetEndRenderEmitter().Throw(&end);
		}
	}
	for (PGUITRRenderObject* object : objects)
		side.Call(&PGUITRRenderObject::SetViewport, "?SetViewport@PGUITRRenderObject@@QAEPAVTViewport@Toshi@@PAV23@@Z",
		          object, nullptr);
	const std::vector<std::string> log = s_aLog;
	scene->DestroyResource();
	renderer.FlushDyingResources();
	return log;
}

template <class Run> void CompareRuns(Run run, unsigned int runs)
{
	for (unsigned int seed = 1; seed <= runs; ++seed)
	{
		INFO("seed ", seed);
		const std::vector<std::string> original = run(true, seed);
		const std::vector<std::string> ours = run(false, seed);
		for (std::size_t i = 0; i < original.size() && i < ours.size(); ++i)
		{
			INFO("line ", i, " after ", i > 0 ? original[i - 1] : "");
			REQUIRE(original[i] == ours[i]);
		}
		REQUIRE(original.size() == ours.size());
		REQUIRE(original.size() >= 20);
	}
}

} // namespace

TEST_SUITE("PGUITRTextureFactory differential" * doctest::skip(PGUIRendererMissing()))
{
	TEST_CASE("textures by number")
	{
		CompareRuns(UseTextures, 40);
	}

	TEST_CASE("pictures")
	{
		CompareRuns(ReadImages, 10);
	}

	TEST_CASE("fewer colours")
	{
		using Quantise16 =
		    Method<void, unsigned char*, int, int, int, int, unsigned char*, int, int, int, int, bool, bool>;
		using Quantise256 = Method<unsigned char, unsigned int*, unsigned char*, int, int, int, unsigned char*, int,
		                           int, int, int, bool, bool>;
		const auto quantise16 =
		    OriginalRenderer<Quantise16>("?QuantiseRGBA16@PGUITRTextureFactory@@IAEXPAEHHHH0HHHH_N1@Z");
		const auto quantise256 =
		    OriginalRenderer<Quantise256>("?QuantisePalette256@PGUITRTextureFactory@@IAEEPAIPAEHHH1HHHH_N2@Z");
		OpenTextureFactory factory;
		InputGenerator random;
		for (int run = 0; run < 200; ++run)
		{
			constexpr int WIDTH = 8;
			constexpr int HEIGHT = 5;
			Bytes source(static_cast<std::size_t>(WIDTH * HEIGHT * 4));
			for (unsigned char& value : source)
				value = static_cast<unsigned char>(random.NextInt(0, 3) * 85);
			const bool grey = random.NextInt(0, 1) == 0;
			const bool alpha = random.NextInt(0, 1) == 0;
			const int channels = random.NextInt(1, 4); // 2 is unknown
			Bytes theirs(source.size()), ours(source.size());
			quantise16(&factory, source.data(), WIDTH, HEIGHT, WIDTH * channels, channels, theirs.data(), WIDTH, HEIGHT,
			           WIDTH * 2, 2, grey, alpha);
			factory.QuantiseRGBA16(source.data(), WIDTH, HEIGHT, WIDTH * channels, channels, ours.data(), WIDTH, HEIGHT,
			                       WIDTH * 2, 2, grey, alpha);
			REQUIRE(theirs == ours);

			std::array<unsigned int, 256> theirPalette = {}, ourPalette = {};
			const int step = random.NextInt(1, 2);
			const unsigned char theirCount = quantise256(&factory, theirPalette.data(), source.data(), 0, HEIGHT, WIDTH,
			                                             theirs.data(), WIDTH, HEIGHT, WIDTH * 2, step, grey, alpha);
			const unsigned char ourCount =
			    factory.QuantisePalette256(ourPalette.data(), source.data(), 0, HEIGHT, WIDTH, ours.data(), WIDTH,
			                               HEIGHT, WIDTH * 2, step, grey, alpha);
			REQUIRE(theirCount == ourCount);
			REQUIRE(theirPalette == ourPalette);
			REQUIRE(theirs == ours);
		}
	}
}

TEST_SUITE("PGUITRTextureFactory")
{
	TEST_CASE("files and sets")
	{
		InputGenerator random;
		const TemporaryFolder folder("jpog_gui_files");
		folder.Write("sprites.tml", MakeSpriteLibrary());
		folder.Write("grey.ppm", MakePPM(random, '5', 8, 4, false));
		const LocalFiles files(folder.Get());
		TestGui gui(false);
		PGUITRTextureFactory& textures = *gui.GetTextures();
		textures.SetTextureRoot("local:.");
		TCStringPool pool;
		int width = 0;
		int height = 0;
		TTextureResource* texture = textures.LoadTTexture(pool.Get("grey.ppm"), width, height);
		REQUIRE(texture != nullptr);
		CHECK(texture->GetWidth() == 8);
		CHECK(width == 8);
		CHECK(height == 4);
		CHECK(textures.LoadTTexture(pool.Get("missing.ppm"), width, height) == nullptr);
		const Bytes broken = {'P', '6'};
		CHECK(textures.ReadPPM(const_cast<unsigned char*>(broken.data()), 2, width, height) == nullptr);

		TMaterialLibraryManager& libraries = *gui.GetRenderer().GetMaterialLibraryManager();
		const unsigned int library = libraries.LoadMaterialLibrary("local:sprites.tml");
		PGUITRTextureFactory::TextureSet set(&textures);
		set.Add("cursor");
		set.Add("arrow");
		CHECK(textures.GetTextureCount() == 2);
		CHECK_FALSE(textures.GetTexture(0)->IsValidated());
		set.Validate();
		CHECK(textures.GetTexture(1)->IsValidated());
		CHECK(textures.GetTextureWidth(1) == 2);
		set.Invalidate(); // only does something to textures without a name
		CHECK(textures.GetTexture(1)->IsValidated());
		libraries.UnloadMaterialLibrary(library);
		textures.ResolveMaterials();
		CHECK_FALSE(textures.GetTexture(1)->IsValidated());

		const auto flag = static_cast<TGUITextureFactory::TextureFlag>(2);
		const auto other = static_cast<TGUITextureFactory::TextureFlag>(4);
		textures.SetTextureFlag(0, flag, true);
		textures.SetTextureFlag(0, other, true);
		textures.SetTextureFlag(0, flag, false);
		CHECK_FALSE(textures.GetTextureFlag(0, flag));
		CHECK(textures.GetTextureFlag(0, other));
	}
}

TEST_SUITE("PGUITRFontFactory differential" * doctest::skip(PGUIRendererMissing()))
{
	TEST_CASE("fonts by number")
	{
		TCStringPool pool;
		const TPCString names[] = {pool.Get("small font"), pool.Get("title"), pool.Get("another")};
		for (const bool original : {true, false})
		{
			TestGui gui(original);
			PGUITRFontFactory* fonts = gui.GetFonts();
			CHECK(fonts->FindFontID(names[0]) == -1);
			CHECK(fonts->GetFontID(names[0]) == 0);
			CHECK(fonts->GetFontID(names[1]) == 1);
			CHECK(fonts->GetFontID(names[0]) == 0);
			CHECK(fonts->FindFontID(names[1]) == 1);
			CHECK(fonts->FindFontID(names[2]) == -1);
			CHECK(fonts->GetFontName(1) == names[1]);
			CHECK(fonts->IsFontIDValid(1));
			CHECK_FALSE(fonts->IsFontIDValid(2));
			CHECK_FALSE(fonts->IsFontIDValid(-1));
			CHECK(gui.GetSide().Call(&PGUITRFontFactory::GetFontCount, "?GetFontCount@PGUITRFontFactory@@QBEHXZ",
			                         fonts) == 2);
		}
	}
}

TEST_SUITE("PGUITRRenderObject differential" * doctest::skip(PGUIRendererMissing()))
{
	TEST_CASE("painting")
	{
		CompareRuns(Paint, 40);
	}
}
