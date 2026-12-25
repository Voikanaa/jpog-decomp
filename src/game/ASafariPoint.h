#pragma once

#include "common/abi.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/strings/TCString.h"

#include <vector>

class ASaveData;
class AUnit;
class AUnitProxy;

// A place on the way of a safari (SimJP.exe). It takes the terrain's cells around it, so that nothing is built there.
class ASafariPoint : public Toshi::TObject, public Toshi::TNodeList<ASafariPoint>::TNode
{
public:
	ASafariPoint();
	explicit ASafariPoint(Toshi::TVector2& position);
	ASafariPoint(const ASafariPoint&) = delete;
	ASafariPoint& operator=(const ASafariPoint&) = delete;
	~ASafariPoint() override; // frees the terrain

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	virtual bool Serialise(ASaveData& data);
	virtual bool Deserialise(ASaveData& data);

	const Toshi::TVector2& GetPosition() const;
	void SetPos(Toshi::TVector2& position); // also takes the terrain
	void RefreshFlags();                    // takes the terrain's cells that are still free
	void RemoveFromTerrain();               // and forgets the animations
	void Destroy();                         // also deletes it

	void SetValid(bool isValid);
	bool IsLinkedToGate();
	void SetLinkedToGate(bool isLinked);
	bool VehicleShouldReduceSpeed();
	void SetVehicleShouldReduceSpeed(bool isSlow);

	// What a gate does when a car is here. `duration` is how often it does it, as in AAnimatableObject.
	void AddAnimationLink(AUnit* unit, Toshi::TCString animation, float duration);
	void PlayLinkedAnimations();
	void RelinkGateAnimation(); // after loading: to the gate that is near

	// The original has no pictures of the ways any more: these only set a flag.
	void BuildDecals();
	void SetDecalVisible(bool isVisible);

private:
	struct AnimationLink
	{
		Toshi::TManagedPtr<AUnitProxy> pUnit;
		Toshi::TCString sName;
		float fDuration = 0.0f;
	};

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	bool HasExistingFlag(const unsigned int& x, const unsigned int& z); // something else is there
	void SetFlag(unsigned char flag);
	void RemoveFlag(unsigned char flag);
	bool IsFlag(unsigned char flag);

	unsigned char m_uiFlags;
	Toshi::TVector2 m_oPosition;
	std::vector<AnimationLink> m_aAnimations;
};
