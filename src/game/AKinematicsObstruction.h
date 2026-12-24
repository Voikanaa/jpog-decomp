#pragma once

#include "common/layout.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TArray.h"
#include "toshi/kernel/math/TVector3.h"

namespace Toshi
{
class TQuaternion;
} // namespace Toshi

class PProperties;

// Something inside a building that units walk around (SimJP.exe), such as the middle of a fountain.
class AKinematicsObstruction : public Toshi::TObject
{
public:
	AKinematicsObstruction();
	~AKinematicsObstruction() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	// The place and direction are the building's.
	virtual bool Initialise(const Toshi::TVector3& position, const Toshi::TQuaternion& rotation,
	                        const PProperties* properties) = 0;
	// Changes where a unit goes, `position`, and its direction.
	virtual void AffectUnit(const Toshi::TVector3& oldPosition, Toshi::TVector3& position,
	                        Toshi::TVector3& direction) = 0;
	virtual float GetEarlyStopRadius(const Toshi::TVector3& position) = 0; // 0 if the position is outside

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

// Keeps units out of the hard radius, and turns them aside within the soft one.
class AKinematicsObstructionCircle : public AKinematicsObstruction
{
public:
	AKinematicsObstructionCircle();
	~AKinematicsObstructionCircle() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool Initialise(const Toshi::TVector3& position, const Toshi::TQuaternion& rotation,
	                const PProperties* properties) override; // false if any of the values is missing
	void AffectUnit(const Toshi::TVector3& oldPosition, Toshi::TVector3& position, Toshi::TVector3& direction) override;
	float GetEarlyStopRadius(const Toshi::TVector3& position) override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TVector3 m_oPosition;
	float m_fHardRadius;
	float m_fSoftRadius;
};

// All obstructions of a building. This class owns them, so only copy an empty one.
class AKinematicsObstructionArray
{
public:
	AKinematicsObstructionArray();
	AKinematicsObstructionArray(const AKinematicsObstructionArray& other);
	AKinematicsObstructionArray& operator=(const AKinematicsObstructionArray& other);
	~AKinematicsObstructionArray();

	// From "NumObstructions" and the sections "Obstruction[0]" and so on. Has none if any of them is wrong.
	bool Initialise(const Toshi::TVector3& position, const Toshi::TVector3& direction, const PProperties* properties);
	void DeleteAll();

	int Size() const;
	AKinematicsObstruction* operator[](int index);

	void AffectUnit(const Toshi::TVector3& oldPosition, Toshi::TVector3& position, Toshi::TVector3& direction);
	float GetEarlyStopRadius(const Toshi::TVector3& position); // the largest

private:
	Toshi::TArray<AKinematicsObstruction*> m_aObstructions;
};

JPOG_ASSERT_SIZE(AKinematicsObstruction, 4);
JPOG_ASSERT_SIZE(AKinematicsObstructionCircle, 0x18);
JPOG_ASSERT_SIZE(AKinematicsObstructionArray, 0x10);
