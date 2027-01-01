#pragma once

#include "game/AUnit.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/math/TSphere.h"

namespace Toshi
{
class TResource;
} // namespace Toshi

class AAccessorCollection;
class AAnimatableObject;
class AAnimBreakpoint;
class AGeomTemplateInstance;
class AResearchItem;
class AUnitComponent;

namespace jpog
{

class AUnitCleaner;

struct LoopSound : public Toshi::TNodeList<LoopSound>::TNode
{
	int channel;
};

} // namespace jpog

// A unit with an animated model and components (SimJP.exe), which all units of the game are.
class AVisibleUnit : public AUnit
{
public:
	enum SetModeType : int
	{
		SETMODE_MODIFIER, // our names: only the part of the full speed that it moves with
		SETMODE_DESIRED,  // also what it speeds up or slows down to
		SETMODE_DIRECT    // also its speed, at once
	};

	enum ShadowType : int
	{
		SHADOW_DEFAULT, // our names; see GetSceneGraphType
		SHADOW_OFF,
		SHADOW_ON
	};

	AVisibleUnit();
	~AVisibleUnit() override;

	Toshi::TClass& GetClass() const override;

	void SetSimLOD(AUnitLOD lod) override;
	AUnitLOD GetSimLOD() const override;
	unsigned char GetCurrentDrive() const override;
	bool DoesSatisfyDrive(unsigned char drive) const override;
	bool DoesSatisfyAnyDrives(unsigned char drives) const override; // ignores `drives`
	void SetAnimatableTranslateDirect(const Toshi::TVector3& position) override;
	void SetSize(float size) override;
	void SetSizeDeltaIncr(float delta, float limit) override;
	void SetSizeDeltaDecr(float delta, float limit) override;
	void SetUnitHashRef(AUnitHashRef* ref) override;
	void SetHashTimeStamp(unsigned int time) override;
	JPOG_CONST_RESULT unsigned int GetHashTimeStamp() const override;
	AUnitHashRef* GetUnitHashRef() const override;
	AUnitNNPerception* GetNNPerception() const override;
	bool IsHashExclude() const override;
	AUnitHashException SetHashException(AUnitHashException exception) override; // returns the old one
	bool IsHashException() const override;
	int GetTraitIndex(const Toshi::TCString& name) override;
	int GetNumTraits() const override;
	const AGeom* GetCollisionGeom() override;
	void RefreshCollisionGeom() override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	void PostDeserialiseLink() override;
	void SetLightingNode(Toshi::TLightingNode* node) override;
	bool OnCreate() override;
	void OnPostCreate() override;
	void OnDestroy() override;

	virtual void SetVisible(bool isVisible);
	virtual void SetRender(bool isRendered);

	// What the breakpoints of the animations call.
	virtual void FootstepCallback(const AAnimBreakpoint* breakpoint);
	virtual void GenSoundCallback(const AAnimBreakpoint* breakpoint);
	virtual void BloodCallback(const AAnimBreakpoint* breakpoint);
	virtual void SparkCallback(const AAnimBreakpoint* breakpoint);
	virtual void SplashCallback(const AAnimBreakpoint* breakpoint);
	virtual void RipUnitAttach(const AAnimBreakpoint* breakpoint);
	virtual void PlayAnimTargetCallback(const AAnimBreakpoint* breakpoint);

	virtual void FillAccessorCollection(AAccessorCollection& collection); // with the components
	virtual void SetResearchUpgradeEffect(AResearchItem* item, bool isSet);
	virtual const Toshi::TSphere& GetBoundingSphere() const;

	// True, and stores the time, if it is another one than the last.
	bool HashTimeStampCheck(unsigned int time);

	AAnimatableObject* GetAnimatableObject() const;
	bool LoadAnimationModels(const Toshi::TCString* modelName); // null for the one of its type
	// How fast the animations play at the unit's speeds.
	float LoadBaseWalkSpeedScale();
	float LoadBaseRunSpeedScale();
	void DestroyAnimationModels();
	void ForceAnimationPositionUpdate();
	Toshi::TResource* GetSceneGraphNode(ShadowType shadow); // where its model belongs
	void MoveUnderSceneGraphNode(Toshi::TResource* node);

	// With a modifier of the speed, which the auto modes take from the unit.
	void SetToAutoRunMode(SetModeType type);
	void SetToAutoWalkMode(SetModeType type);
	void SetToRunMode(SetModeType type, float modifier);
	void SetToWalkMode(SetModeType type, float modifier);

	void AddComponent(AUnitComponent& component); // takes it over
	void AddNewComponent(const Toshi::TClass& type);
	int GetNumComponents() const;
	int GetComponentIndex(const Toshi::TClass& type) const; // -1 if there is none
	// Null if there is none.
	AUnitComponent* GetComponent(const Toshi::TClass& type);
	const AUnitComponent* GetComponent(const Toshi::TClass& type) const;
	AUnitComponent* GetComponentExactly(const Toshi::TClass& type);
	const AUnitComponent* GetComponentExactly(const Toshi::TClass& type) const;
	AUnitComponent* GetComponent(int index);
	const AUnitComponent* GetComponent(int index) const;
	bool ReplaceComponent(const Toshi::TClass& type, AUnitComponent& component); // false if there is none
	void GetComponents(const Toshi::TClass& type, Toshi::TNodeList<Toshi::TNodeWrapper<AUnitComponent>>& components);
	void GetComponents(const Toshi::TPCString& name,
	                   Toshi::TNodeList<Toshi::TNodeWrapper<AUnitComponent>>& components); // does nothing
	void SerialiseComponents(ASaveData& data);
	void DeserialiseComponents(ASaveData& data);         // makes them
	void DeserialiseExistingComponents(ASaveData& data); // must be the same as in the file
	void PostDeserialiseLinkComponents();
	void SetAutoSerialiseComponents(bool isOn); // whether they are saved with the unit

	void AddLoopSound(int channel); // that ends with the unit

	// These return the old value.
	bool SetHashing(bool isOn);
	bool SetControl(bool isOn);
	bool SetMovement(bool isOn);
	bool SetAesthetics(bool isOn);
	bool SetHashExclude(bool isExcluded);

	static AUnitOrders* TSTDCALL StaticGetOrders();

	static Toshi::TClass m_sClass;

protected:
	void Imp_UpdateControl(float time) override;
	bool Imp_UpdateMovement(float time) override;
	void Imp_UpdateAesthetics(float time) override;
	void DeleteComponents() override;

	virtual void LoadINX(); // the effects of the animations, from the unit's file
	virtual void CreateCollisionGeom();
	virtual void SetAnimBreakpoints();
	virtual float GetAutoWalkSpeedModifier();
	virtual float GetAutoRunSpeedModifier();
	virtual void OnRenderChange(bool isRendered);
	virtual bool InitialLoadSteeringObject(const Toshi::TClass& type);
	virtual void GetSceneGraphType(bool& hasShadow, int& kind); // see jpog::GetSceneNode

	static AAccessorTable* TSTDCALL StaticGetAccessorTable();

	void LoadParticlesFromINX();
	void LoadSoundBreakPointsFromINX();
	void LoadBreakPointDataFromIni();
	void AddAnimBreakPoint(int sound, float time, char* animation);
	void StopAllLoopSounds();
	bool StopLoopSound(int sound);  // false if it doesn't play
	int GetLoopingSound(int sound); // its channel, or -1

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	friend class jpog::AUnitCleaner;
	void SetSpeedMode(SetModeType type, float modifier, bool isRunning);

	AAnimatableObject* m_pAnimatableObject;
	Toshi::TNodeList<jpog::LoopSound> m_oLoopSounds;
	AUnitLOD m_eSimLOD;
	AUnitComponent** m_apComponents;
	int m_iNumComponents;
	AUnitHashException m_eHashException;
	AUnitHashRef* m_pHashRef;
	unsigned int m_uiHashTime;
	AUnitNNPerception* m_pPerception;

protected:
	unsigned short m_uiSatisfiedDrives; // our name: a bit for each

private:
	bool m_bIsGeomOld;

protected:
	mutable Toshi::TSphere m_oBoundingSphere;

private:
	AGeomTemplateInstance* m_pCollisionGeom;
	bool m_bAutoSerialiseComponents;
};

JPOG_ASSERT_SIZE(AVisibleUnit, 0x7C);
