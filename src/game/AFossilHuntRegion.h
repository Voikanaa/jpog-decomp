#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/strings/TCStringPool.h"

// A place where fossils are dug up (SimJP.exe). AFossilHuntManager reads them from the game's data.
class AFossilHuntRegion : public Toshi::TObject, public Toshi::TNodeList<AFossilHuntRegion>::TNode
{
public:
	AFossilHuntRegion();
	AFossilHuntRegion(const AFossilHuntRegion&) = delete;
	AFossilHuntRegion& operator=(const AFossilHuntRegion&) = delete;
	~AFossilHuntRegion() override;

	Toshi::TClass& GetClass() const override;

	Toshi::TPCString GetName() const;
	Toshi::TLString GetTitle() const;
	const Toshi::TVector2& GetPosition() const; // on the map

	// The name of a texture file as the GUI has it: "Fosl/bone.tga" becomes "Fsl_bone".
	static void TSTDCALL ConvertTextureName(Toshi::TCString& name);

	static Toshi::TClass m_sClass;

	Toshi::TPCString m_sName;
	Toshi::TLString m_sTitle;
	Toshi::TVector2 m_oPosition;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(AFossilHuntRegion, 0x20);
