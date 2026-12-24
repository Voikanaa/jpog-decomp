#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/gui/TGUIContexts.h"
#include "toshi/kernel/containers/TArray.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/kernel/strings/TCStringPool.h"

namespace Toshi
{

class TSpriteMaterial;
class TSpriteShader;
class TTextureResource;

} // namespace Toshi

class PGUITRDisplayContext;

// The GUI's textures by number (PGUIRenderer.dll): sprite materials of the loaded material libraries, or textures
// that something else made. A number stays the same while its material library comes and goes.
class PGUITRTextureFactory : public Toshi::TGUITextureFactory
{
public:
	class Texture
	{
		friend class PGUITRTextureFactory;

	public:
		Texture(const Toshi::TPCString& name, PGUITRTextureFactory* factory, bool validate);
		// Owns the material if the name is empty.
		Texture(const Toshi::TPCString& name, PGUITRTextureFactory* factory, Toshi::TSpriteMaterial* material,
		        int width, int height);
		~Texture();

		// Looks up the material with the texture's name.
		void Validate();
		void Invalidate();
		bool IsValidated();

		const Toshi::TPCString& GetName() const;
		Toshi::TSpriteMaterial* GetMaterial() const;
		int GetWidth(); // -1 until it is known
		int GetHeight();
		bool GetFlag(TextureFlag flag) const;
		void SetFlag(TextureFlag flag, bool value);

	protected:
		void SetMaterial(Toshi::TSpriteMaterial* material, int width, int height);

	private:
		Toshi::TPCString m_oName;
		PGUITRTextureFactory* m_pFactory;
		Toshi::TSpriteMaterial* m_pMaterial = nullptr;
		Toshi::TTextureResource* m_pTexture = nullptr; // from ReplaceTexture
		int m_iWidth = -1;
		int m_iHeight = -1;
		int m_iFlags = 0; // the original doesn't set it
		bool m_bUnknown1C = false;
	};

	// Textures that are looked up together.
	class TextureSet
	{
	public:
		explicit TextureSet(PGUITRTextureFactory* factory);
		~TextureSet();
		void Add(const char* name);
		void Validate();
		void Invalidate();

	private:
		class Node : public Toshi::TNodeList<Node>::TNode
		{
		public:
			explicit Node(Texture* texture) : m_pTexture(texture) {}
			Texture* m_pTexture;
		};

		Toshi::TNodeList<Node> m_oTextures;
		PGUITRTextureFactory* m_pFactory;
	};

	PGUITRTextureFactory();
	~PGUITRTextureFactory() override;
	void Create(PGUITRDisplayContext* context);

	Toshi::TClass& GetClass() const override;
	// A new number if the name is new. The material is only looked up by ResolveMaterials.
	short GetTextureID(const Toshi::TPCString& name) override;
	short FindTextureID(const Toshi::TPCString& name) override;
	const Toshi::TPCString& GetTextureName(short id) const override;
	short GetTextureWidth(short id) const override;
	short GetTextureHeight(short id) const override;
	bool GetTextureFlag(short id, TextureFlag flag) const override;
	void SetTextureFlag(short id, TextureFlag flag, bool value) override;
	short GetFirstTextureID() const override;
	short GetNextTextureID(short id) const override;
	virtual short ReserveTextureID(const Toshi::TPCString& name);
	virtual bool IsTextureIDValid(short id) const;
	// Reads a `.ppm` file below the texture root.
	virtual Toshi::TTextureResource* LoadTTexture(const Toshi::TPCString& name, int& width, int& height);

	// A new number for a texture, which the caller still owns.
	short GetTextureID(Toshi::TTextureResource* texture);
	// Destroys the texture of the last call for this number, and owns the new one.
	void ReplaceTexture(short id, Toshi::TTextureResource* texture);
	void DestroyTexture(short id);
	Texture* GetTexture(const Toshi::TPCString& name);
	Texture* GetTexture(short id);
	int GetTextureCount() const; // with the destroyed ones
	Toshi::TSpriteShader* GetShader();
	void SetTextureRoot(const Toshi::TCString& root);
	// Looks the textures' materials up again after a material library was loaded or unloaded.
	void ResolveMaterials();

	// Netpbm's binary formats, but with the colours as blue, green, red: P5 (grey), P6 and P7 (with alpha and P5's
	// header). Null if the width or the height isn't a power of two.
	Toshi::TTextureResource* ReadPPM(unsigned char* data, int size, int& width, int& height);

	PGUIRENDERER_DATA static Toshi::TClass m_sClass;

protected:
	short AllocateTextureID();

	// To 1 bit of alpha and 5 of each colour. Only the first five parameters, `target` and `alpha` matter.
	void QuantiseRGBA16(unsigned char* source, int width, int height, int pitch, int channels, unsigned char* target,
	                    int targetWidth, int targetHeight, int targetPitch, int targetChannels, bool grey, bool alpha);
	// To numbers of palette entries, which it returns the number of. Nothing uses it.
	unsigned char QuantisePalette256(unsigned int* palette, unsigned char* source, int pitch, int height, int width,
	                                 unsigned char* target, int targetWidth, int targetHeight, int targetPitch,
	                                 int targetStep, bool grey, bool alpha);
	unsigned char InsertColour(unsigned int* palette, unsigned char& count, unsigned int colour);
	// Whether every pixel is either opaque or invisible.
	bool TestRGBA16(unsigned char* data, int width, int height, int pitch, int channels);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TArray<Texture*> m_aTextures{10, 0}; // null for destroyed ones
	Toshi::TCString m_oTextureRoot;
	PGUITRDisplayContext* m_pDisplayContext = nullptr;
};

JPOG_ASSERT_SIZE(PGUITRTextureFactory::Texture, 0x20);
JPOG_ASSERT_SIZE(PGUITRTextureFactory::TextureSet, 0x14);
JPOG_ASSERT_SIZE(PGUITRTextureFactory, 0x20);
