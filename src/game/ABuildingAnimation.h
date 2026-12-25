#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "game/AUnitProxy.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TManagedPtr.h"

namespace Toshi
{
class TCString;
class TLightingNode;
class TPCString;
} // namespace Toshi

class ALocator;
class ASaveData;
class AUnit;
class AUnitBuilding;
class PProperties;

// Something that moves on a building (SimJP.exe): the "Animation" sections of the unit's file name the class. Units
// that walk through the building can have to wait for it; `code` tells what part of it their path is.
class ABuildingAnimation : public Toshi::TObject
{
public:
	ABuildingAnimation();
	ABuildingAnimation(const ABuildingAnimation&) = delete;
	ABuildingAnimation& operator=(const ABuildingAnimation&) = delete;
	~ABuildingAnimation() override;

	Toshi::TClass& GetClass() const override;

	// Null if the properties name no known class ("Type").
	static ABuildingAnimation* TSTDCALL CreateBuildingAnimation(AUnitBuilding& building, int index,
	                                                            const PProperties* properties);

	virtual bool DoesSerialise();
	virtual bool Serialise(ASaveData& data);
	virtual bool Deserialise(ASaveData& data);
	virtual void Update(float time);
	virtual bool DoesMatchAnimationName(const Toshi::TCString& name);
	virtual void Play();
	virtual void Stop();
	virtual int GetPathCodeForName(Toshi::TPCString& name);
	virtual bool CanPathUserEnter(AUnit& unit, int code);
	virtual bool CanPathUserExit(AUnit& unit, int code);
	virtual void PathUserEnter(AUnit& unit, int code);
	virtual void PathUserExit(AUnit& unit, int code);
	virtual void SetLightingNode(Toshi::TLightingNode* node);
	virtual void OnRenderChange(bool isRendered);

	ALocator* GetLocator(); // where it is on the building; null if the file names none

	static Toshi::TClass m_sClass;

protected:
	virtual void Create(AUnitBuilding& building, int index, const PProperties* properties);
	virtual int GetLocatorID();

	// Animations of the building's own model.
	void PlayAnimation(const Toshi::TPCString& name, bool isLooped, bool isLastPoseLocked);
	void PlayAnimationInstant(const Toshi::TPCString& name); // shows its end
	bool IsAnimationPlaying(const Toshi::TPCString& name) const;
	void StopAnimation(const Toshi::TPCString& name);

	const AUnitBuilding& GetOwnerBuilding() const;
	AUnitBuilding& GetOwnerBuilding();

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TManagedPtr<AUnitProxy> m_pBuilding;
	int m_iLocator = 0;
};
JPOG_ASSERT_SIZE(ABuildingAnimation, 0xC);
