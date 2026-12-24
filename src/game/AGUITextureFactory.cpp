#include "game/AGUITextureFactory.h"

#include <new>

using namespace Toshi;

// The version is assumed, as for the placeholder tasks (ASystemTasks.h).
TClass AGUITextureFactory::m_sClass("AGUITextureFactory", &PGUITRTextureFactory::m_sClass, CreateObject,
                                    CreateObjectInPlace, InitialiseStatic, DeinitialiseStatic, 0x10000);

AGUITextureFactory::AGUITextureFactory()
{
}

AGUITextureFactory::~AGUITextureFactory()
{
}

TClass& AGUITextureFactory::GetClass() const
{
	return m_sClass;
}

// The original also builds the texture's path from the root, but never uses it.
TTextureResource* AGUITextureFactory::LoadTTexture(const TPCString& name, int& width, int& height)
{
	return PGUITRTextureFactory::LoadTTexture(name, width, height);
}

TObject* TSTDCALL AGUITextureFactory::CreateObject()
{
	return new AGUITextureFactory();
}

TObject* TSTDCALL AGUITextureFactory::CreateObjectInPlace(void* memory)
{
	return memory == nullptr ? nullptr : new (memory) AGUITextureFactory();
}

void TSTDCALL AGUITextureFactory::InitialiseStatic()
{
}

void TSTDCALL AGUITextureFactory::DeinitialiseStatic()
{
}
