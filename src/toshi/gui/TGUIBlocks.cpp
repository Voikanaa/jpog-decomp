#include "toshi/gui/TGUIBlocks.h"

#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyReader.h"
#include "ppropertyparser/PPropertyValue.h"
#include "ppropertyparser/PPropertyWriter.h"
#include "toshi/gui/TGUIContexts.h"
#include "toshi/gui/TGUIFont.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/gui/TGUIStyle.h"
#include "toshi/gui/TGUITextureAnimation.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/gui/TGUIWidget.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TMinterm.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

#include <memory>

// Blocks can't be created by name, as they need an interface.
#define JPOG_DEFINE_BLOCK(Class, Name, PriorityValue) \
	JPOG_DEFINE_ABSTRACT_CLASS(Class, PPropertyBlock) \
	Class::Class(TGUIInterface* interface_) \
	    : PPropertyBlock(TSystem::GetCStringPool()->Get(Name), static_cast<Priority>(PriorityValue)), \
	      m_pInterface(interface_) \
	{ \
	} \
	Class::~Class() = default;

namespace Toshi
{

JPOG_DEFINE_BLOCK(TGUITextureBlock, "textures", 1)
JPOG_DEFINE_BLOCK(TGUITextureSectionBlock, "texturesections", 1)
JPOG_DEFINE_BLOCK(TGUITextureAnimationBlock, "textureanimations", 1)
JPOG_DEFINE_BLOCK(TGUIFontBlock, "font", 1)
JPOG_DEFINE_BLOCK(TGUIStyleBlock, "style", 2)
JPOG_DEFINE_BLOCK(TGUIStringBlock, "strings", 1)

JPOG_DEFINE_ABSTRACT_CLASS(TGUIDialogBlock, PPropertyBlock)

bool TGUIDialogBlock::sm_bInitialisedStatics = false;
TPCString TGUIDialogBlock::sm_psSkuFunction;

namespace
{

// What a line about a part of a texture has in common.
struct SectionLine
{
	TPCString m_oName;
	TPCString m_oTexture;
	float m_fFrequency = 0.0f; // only of animations
	int m_iX = 0;
	int m_iY = 0;
	int m_iWidth = 0;
	int m_iHeight = 0;
	int m_iRotation = 0;
	bool m_bWrap = false;
	bool m_bMirrorX = false;
	bool m_bMirrorY = false;
};

PPropertyValue NextValue(PPropertyReader* reader)
{
	return reader->Token2Value(reader->GetLexer()->GetNextToken());
}

// Lines start with a name.
bool IsLineNext(PPropertyReader* reader)
{
	const TFileLexer::TokenType type = reader->GetLexer()->PeekNextToken(0).GetType();
	return type == TFileLexer::TOKEN_STRING || type == TFileLexer::TOKEN_IDENT;
}

SectionLine ReadLine(PPropertyReader* reader, bool animation)
{
	SectionLine line;
	line.m_oName = NextValue(reader).GetTPCString();
	line.m_oTexture = NextValue(reader).GetTPCString();
	if (animation)
		line.m_fFrequency = NextValue(reader).GetFloat();
	line.m_iX = NextValue(reader).GetInteger();
	line.m_iY = NextValue(reader).GetInteger();
	line.m_iWidth = NextValue(reader).GetInteger();
	line.m_iHeight = NextValue(reader).GetInteger();
	line.m_iRotation = NextValue(reader).GetInteger();
	line.m_bWrap = NextValue(reader).GetBoolean();
	line.m_bMirrorX = NextValue(reader).GetBoolean();
	line.m_bMirrorY = NextValue(reader).GetBoolean();
	return line;
}

short FindTexture(PPropertyReader* reader, const TGUIInterface* interface_, const TPCString& name)
{
	const short texture = interface_->FindTexture(name);
	if (texture == -1)
		reader->Error(TFileLexerUTF8::Token(),
		              TCString("Couldn't find texture named '") + name.GetCString() + TCString("'"));
	return texture;
}

template <class T> void PutValue(PPropertyWriter* writer, const T& value)
{
	writer->Put(value);
	writer->PutSpace();
}

// Up to the last value, without what follows it.
void PutLine(PPropertyWriter* writer, const TGUIInterface* interface_, const TGUITextureSection& section,
             const float* frequency)
{
	PutValue(writer, section.GetName());
	PutValue(writer, interface_->GetTextureFactory()->GetTextureName(section.GetTexture()));
	if (frequency != nullptr)
		PutValue(writer, *frequency);
	PutValue(writer, static_cast<int>(section.GetX()));
	PutValue(writer, static_cast<int>(section.GetY()));
	PutValue(writer, static_cast<int>(section.GetWidth()));
	PutValue(writer, static_cast<int>(section.GetHeight()));
	PutValue(writer, static_cast<int>(section.GetRotation()));
	PutValue(writer, section.GetWrap());
	PutValue(writer, section.GetMirrorX());
	writer->Put(section.GetMirrorY());
}

// The object a block's properties describe, or null after an error. The original doesn't delete one of a wrong class.
template <class T>
std::unique_ptr<T> ReadObject(PPropertyReader* reader, TGUIInterface* interface_, const PProperties& properties,
                              const char* wrongClass, bool& created)
{
	std::unique_ptr<TGUIDeserialisable> object(TGUIDeserialisable::Create(interface_, &properties));
	created = object != nullptr && object->IsA(T::m_sClass);
	if (object != nullptr && !created)
		reader->Error(TCString(wrongClass));
	if (!created || !object->Deserialise(&properties))
		return nullptr;
	return std::unique_ptr<T>(static_cast<T*>(object.release()));
}

// A block for each object of the list.
template <class T> bool WriteObjects(PPropertyWriter* writer, const TPCString& header, const TNodeList<T>& objects)
{
	for (T* object = objects.Begin(); object != objects.End(); object = object->Next())
	{
		if (!writer->PutBlockHeader(header))
			return false;
		PProperties properties;
		object->Serialise(&properties);
		if (!writer->PutPropertyBlock(&properties))
			return false;
	}
	return true;
}

} // namespace

bool TGUITextureBlock::Load(PPropertyReader* reader)
{
	delete reader->LoadPropertyBlock();
	return true;
}

bool TGUITextureBlock::Save(PPropertyWriter*)
{
	return true;
}

bool TGUITextureSectionBlock::Load(PPropertyReader* reader)
{
	while (IsLineNext(reader))
	{
		const SectionLine line = ReadLine(reader, false);
		if (!reader->GetLexer()->Expect(TFileLexer::TOKEN_SEMI))
			return false;
		const short texture = FindTexture(reader, m_pInterface, line.m_oTexture);
		if (texture == -1)
			return false;
		TGUITextureSection* section = m_pInterface->FindTextureSection(line.m_oName);
		if (section == nullptr)
			section = m_pInterface->AddTextureSection(new TGUITextureSection());
		section->Set(texture, line.m_oName, line.m_iX, line.m_iY, line.m_iWidth, line.m_iHeight, line.m_iRotation,
		             line.m_bWrap, line.m_bMirrorX, line.m_bMirrorY);
	}
	return true;
}

bool TGUITextureSectionBlock::Save(PPropertyWriter* writer)
{
	if (!writer->PutBlockHeader(GetName()))
		return false;
	const TNodeList<TGUITextureSection>& sections = m_pInterface->GetTextureSectionList();
	for (TGUITextureSection* section = sections.Begin(); section != sections.End(); section = section->Next())
	{
		if (!section->IsExactly(TGUITextureSection::m_sClass))
			continue;
		PutLine(writer, m_pInterface, *section, nullptr);
		writer->PutEndLine();
	}
	return true;
}

bool TGUITextureAnimationBlock::Load(PPropertyReader* reader)
{
	while (IsLineNext(reader))
	{
		const SectionLine line = ReadLine(reader, true);
		const short texture = FindTexture(reader, m_pInterface, line.m_oTexture);
		if (texture == -1)
			return false;
		if (m_pInterface->FindTextureSection(line.m_oName) != nullptr)
		{
			// The original's message has the texture's name.
			reader->Error(TCString("Texture section '") + line.m_oName.GetCString() + TCString("' already declared!"));
			return false;
		}
		PPropertyValue frames;
		if (!reader->GetValue(frames) || !frames.IsType(PPropertyValue::TYPE_ARRAY) ||
		    !frames.GetArray()->CanBeTypeArray(PPropertyValue::TYPE_ARRAY, -1))
		{
			reader->Error(TCString("Expected list of texture coordinates!"));
			return false;
		}
		if (!reader->GetLexer()->Expect(TFileLexer::TOKEN_SEMI))
			return false;

		const TArray<PPropertyValue>& boxes = frames.GetArray()->GetValues();
		auto animation = std::make_unique<TGUITextureAnimation>(
		    texture, line.m_oName, boxes.GetNumElements(), line.m_fFrequency, line.m_iX, line.m_iY, line.m_iWidth,
		    line.m_iHeight, line.m_iRotation, line.m_bWrap, line.m_bMirrorX, line.m_bMirrorY);
		for (int i = 0; i < boxes.GetNumElements(); ++i)
		{
			const PPropertyValueArray* box = boxes[i].GetArray();
			if (!box->CanBeTypeArray(PPropertyValue::TYPE_INT, 4))
			{
				reader->Error(TCString("Expected a set of texture coordinates!"));
				return false;
			}
			const TArray<PPropertyValue>& values = box->GetValues();
			TGUITextureAnimation::Frame& frame = animation->GetFrames()[i];
			frame.m_uiX = static_cast<unsigned short>(values[0].GetInteger());
			frame.m_uiY = static_cast<unsigned short>(values[1].GetInteger());
			frame.m_uiWidth = static_cast<unsigned short>(values[2].GetInteger());
			frame.m_uiHeight = static_cast<unsigned short>(values[3].GetInteger());
		}
		m_pInterface->AddTextureSection(animation.release());
	}
	return true;
}

bool TGUITextureAnimationBlock::Save(PPropertyWriter* writer)
{
	if (!writer->PutBlockHeader(GetName()))
		return false;
	const TNodeList<TGUITextureSection>& sections = m_pInterface->GetTextureSectionList();
	for (TGUITextureSection* section = sections.Begin(); section != sections.End(); section = section->Next())
	{
		if (!section->IsExactly(TGUITextureAnimation::m_sClass))
			continue;
		auto* animation = static_cast<TGUITextureAnimation*>(section);
		auto* frames = new PPropertyValueArray();
		const PPropertyValue framesValue(frames);
		for (int i = 0; i < animation->GetFrames().GetNumElements(); ++i)
		{
			const TGUITextureAnimation::Frame& frame = animation->GetFrames()[i];
			auto* box = new PPropertyValueArray();
			const PPropertyValue boxValue(box);
			for (const unsigned short value : {frame.m_uiX, frame.m_uiY, frame.m_uiWidth, frame.m_uiHeight})
				box->GetValues().Push(PPropertyValue(static_cast<int>(value)));
			frames->GetValues().Push(boxValue);
		}
		const float frequency = animation->GetFrequency();
		PutLine(writer, m_pInterface, *animation, &frequency);
		writer->PutSpace();
		writer->Put(framesValue);
		writer->PutEndLine();
	}
	return true;
}

bool TGUIFontBlock::Load(PPropertyReader* reader)
{
	const std::unique_ptr<PProperties> properties(reader->LoadPropertyBlock());
	if (properties == nullptr)
		return true;
	bool created;
	std::unique_ptr<TGUIFont> font =
	    ReadObject<TGUIFont>(reader, m_pInterface, *properties, "Font is not a TGUIFont!", created);
	if (font == nullptr)
		return created;
	if (m_pInterface->FindFont(font->GetName()) == nullptr)
		m_pInterface->AddFont(font.release());
	else
		reader->Warning(TCString("TGUIFontBlock::Load(): ignoring duplicate font '") + font->GetName().GetCString() +
		                TCString("'"));
	return true;
}

bool TGUIFontBlock::Save(PPropertyWriter* writer)
{
	return WriteObjects(writer, GetName(), m_pInterface->GetFontList());
}

bool TGUIStyleBlock::Load(PPropertyReader* reader)
{
	const std::unique_ptr<PProperties> properties(reader->LoadPropertyBlock());
	if (properties == nullptr)
		return true;
	bool created;
	std::unique_ptr<TGUIStyle> style =
	    ReadObject<TGUIStyle>(reader, m_pInterface, *properties, "Top-level style is not a TGUIStyle!", created);
	if (style != nullptr)
		m_pInterface->AddStyleInstance(style.release());
	return created;
}

bool TGUIStyleBlock::Save(PPropertyWriter* writer)
{
	return WriteObjects(writer, GetName(), m_pInterface->GetStyleInstanceList());
}

TGUIDialogBlock::TGUIDialogBlock(TGUIInterface* interface_)
    : PPropertyBlock(TSystem::GetCStringPool()->Get("dialog"), static_cast<Priority>(3)), m_pInterface(interface_)
{
	if (!sm_bInitialisedStatics)
		sm_psSkuFunction = TSystem::GetCStringPool()->Get("skufunction");
	sm_bInitialisedStatics = true;
}

TGUIDialogBlock::~TGUIDialogBlock() = default;

// For all versions of the game: the original doesn't read what Save writes about them.
bool TGUIDialogBlock::Load(PPropertyReader* reader)
{
	const std::unique_ptr<PProperties> properties(reader->LoadPropertyBlock());
	if (properties == nullptr)
		return true;
	std::unique_ptr<TGUIDeserialisable> object(TGUIDeserialisable::Create(m_pInterface, properties.get()));
	if (object == nullptr) // the original crashes
		return false;
	if (!object->IsA(TGUIWidget::m_sClass))
	{
		reader->Error(TCString("Top-level dialog is not a TGUIWidget!"));
		return false;
	}
	object->Deserialise(properties.get()); // kept even after an error
	TSumOfMinterms skus(1);                // without any minterms
	m_pInterface->AddTopLevelInstance(static_cast<TGUIWidget*>(object.release()), skus);
	return true;
}

bool TGUIDialogBlock::Save(PPropertyWriter* writer)
{
	const TNodeList<TGUIInterface::TopLevelInfo>& dialogs = m_pInterface->GetTopLevelInstanceList();
	for (TGUIInterface::TopLevelInfo* dialog = dialogs.Begin(); dialog != dialogs.End(); dialog = dialog->Next())
	{
		if (!writer->PutBlockHeader(GetName()))
			return false;
		PProperties properties;
		if (dialog->m_oSkus.GetCount() != 0)
			properties.PutProperty(sm_psSkuFunction, PPropertyValue(dialog->m_oSkus.MakeFunctionString(
			                                             TMinterm::ms_aEnglishOpNames, m_pInterface->GetSkuArray())));
		dialog->m_pWidget->Serialise(&properties);
		if (!writer->PutPropertyBlock(&properties))
			return false;
	}
	return true;
}

bool TGUIStringBlock::Load(PPropertyReader* reader)
{
	const std::unique_ptr<PProperties> properties(reader->LoadPropertyBlock());
	if (properties == nullptr)
		return true;
	for (auto property = properties->Begin(); property != properties->End(); ++property)
	{
		const TPWString text =
		    TSystem::GetWStringPool()->Get(TWString(property->GetValue()->GetTPCString().GetCString()));
		TSystem::GetLocale()->Insert(property->GetName().GetName(), text);
	}
	return true;
}

// Only what is in use: strings of the GUI itself and those only the locale refers to are left out.
bool TGUIStringBlock::Save(PPropertyWriter* writer)
{
	if (!writer->PutBlockHeader(GetName()))
		return false;
	PProperties properties;
	const TLocale::NamedStrings& strings = TSystem::GetLocale()->GetNamedStrings();
	for (int i = 0; i < strings.Count(); ++i)
	{
		const TLocalisedString* string = strings[i].second;
		const TPCString& name = string->GetIdentifierString();
		if (name.GetCString().Compare("TGUI", 4) != 0 && string->m_iRefCount > 1)
			properties.PutProperty(name, PPropertyValue(string->GetLocalisedString()));
	}
	return writer->PutPropertyBlock(&properties);
}

} // namespace Toshi
