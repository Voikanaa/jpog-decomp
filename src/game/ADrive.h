#pragma once

#include "common/layout.h"
#include "toshi/kernel/TObject.h"

class AActiveUnit;
class ASaveData;

// What every class of drives, groups and systems declares.
#define JPOG_DECLARE_DRIVE_CLASS(Class) \
public: \
	Class(); \
	~Class() override; \
	Toshi::TClass& GetClass() const override; \
	static Toshi::TClass m_sClass; \
\
private: \
	static Toshi::TObject* TSTDCALL CreateObject(); \
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory); \
	static void TSTDCALL InitialiseStatic(); \
	static void TSTDCALL DeinitialiseStatic();

// How strong a drive is. The type is its index within the group, except in the result of a whole group.
struct ADriveValue
{
	unsigned int m_uiType;
	float m_fValue;
};

// Something that a dinosaur or a person can want, such as food (SimJP.exe). It is as strong as the need, less if the
// unit doesn't perceive what it needs.
class ADrive : public Toshi::TObject
{
	JPOG_DECLARE_DRIVE_CLASS(ADrive)

public:
	virtual bool Create(unsigned int index, const AActiveUnit& unit);
	virtual void Update(const AActiveUnit& unit);
	virtual bool Serialise(ASaveData& data);
	virtual bool Deserialise(ASaveData& data);

	unsigned int GetDriveType(); // an id of ADrivesEnumeration
	unsigned int GetDriveTypeA();
	ADriveValue GetDriveValue();
	float GetLastDriveValue();
	void SetLastDriveValue(float value);
	float GetN();
	float GetA();

protected:
	virtual float Need(const AActiveUnit& unit) = 0;  // 0 to 1
	virtual float Avail(const AActiveUnit& unit) = 0; // 0 to 1

	ADriveValue m_oValue;
	float m_fLastValue; // see ADriveGroup::Hysteresis
	// The value is the need times N (what counts if nothing is available), rising to 1 + A.
	unsigned int m_uiType;
	float m_fN;
	float m_fA;
};

JPOG_ASSERT_SIZE(ADrive, 0x1C);

// Drives of which the strongest one counts.
class ADriveGroup : public Toshi::TObject
{
	JPOG_DECLARE_DRIVE_CLASS(ADriveGroup)

public:
	virtual bool Create(const AActiveUnit& unit) = 0;
	virtual ADriveValue Result(); // with the type of the drive
	virtual void UpdateDrives(const AActiveUnit& unit);
	virtual bool Serialise(ASaveData& data);
	virtual bool Deserialise(ASaveData& data);
	virtual ADriveValue CalcDriveGroup() = 0;

protected:
	// Between the limits the drive keeps the value it had before.
	ADriveValue Hysteresis(ADrive& drive, float low, float high);
	void InitHysteresis(ADrive& drive, float low, float high); // from the nearer limit
	ADriveValue Clamp(const ADriveValue& value, float highest);
	ADriveValue Threshold(const ADriveValue& value, float lowest); // 0 unless it is higher
	ADriveValue Max(unsigned int count, ...);                      // the first of the highest ADriveValues

	int m_iNumDrives;
	ADrive** m_ppDrives;
};

JPOG_ASSERT_SIZE(ADriveGroup, 0xC);

// All drives of a unit. The first groups are more important.
class ADriveSystem : public Toshi::TObject
{
	JPOG_DECLARE_DRIVE_CLASS(ADriveSystem)

public:
	virtual bool Create(const AActiveUnit& unit) = 0;
	virtual unsigned char CalcPrimaryDrive(); // 1 (idle) if there is none
	virtual void UpdateDrives(const AActiveUnit& unit);
	virtual bool Subsume(float value); // whether a group with this value takes over
	virtual bool Serialise(ASaveData& data);
	virtual bool Deserialise(ASaveData& data);

protected:
	int m_iNumGroups;
	ADriveGroup** m_ppGroups;
};

JPOG_ASSERT_SIZE(ADriveSystem, 0xC);

// Decides what a unit does.
class ADriveManager : public Toshi::TObject
{
	JPOG_DECLARE_DRIVE_CLASS(ADriveManager)

public:
	bool Create(const AActiveUnit& unit); // false for units without drives
	virtual bool Serialise(ASaveData& data);
	virtual bool Deserialise(ASaveData& data);

	void CalcPrimaryDrive(const AActiveUnit& unit, float time); // every one or three seconds
	void ForceRefresh();
	unsigned char GetPrimaryDrive() const;
	void SetPrimaryDrive(unsigned char drive);

protected:
	void UpdateDrives(const AActiveUnit& unit);

private:
	unsigned char m_ucPrimaryDrive;
	ADriveSystem* m_pSystem;
	float m_fTime; // since the last update
};

JPOG_ASSERT_SIZE(ADriveManager, 0x10);
