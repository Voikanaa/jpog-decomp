#pragma once

#include "common/layout.h"
#include "game/AInteriorNetworkNames.h"
#include "game/AUnitProxy.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/math/TMath.h"

namespace Toshi
{
class TVector3;
} // namespace Toshi

class AInteriorPathData;
class ASaveData;
class AUnit;
class AUnitBuilding;

// A path through a building (SimJP.exe). Units walk along it one after the other and can queue on it.
class AInteriorPath : public Toshi::TObject
{
public:
	// Where a unit is on its path. The unit's ABuildingSteer has it.
	class AUserData
	{
	public:
		enum Flag : int // our names
		{
			FLAG_INITIAL = 1, // hasn't entered the path yet
			FLAG_QUEUED = 2,
			FLAG_ANIMATED = 4 // see AInteriorAnimatingPath
		};

		AUserData();
		AUserData(const AUserData& other) = default;
		AUserData& operator=(const AUserData& other);

		bool Serialise(ASaveData& data, AUnitBuilding& building);
		bool Deserialise(ASaveData& data);
		void PostDeserialiseLink(AUnitBuilding& building);

		void SetInitialPath(AInteriorPath* path);
		AInteriorPath* GetCurrentPath();
		void SetFlag(Flag flag);
		void ClearFlag(Flag flag);
		bool GetFlag(Flag flag);
		float GetTime();

		// For special paths.
		float GetSpecialTime();
		void SetSpecialTime(float time);
		void IncreaseSpecialTime(float time);
		int GetSpecialState();
		void SetSpecialState(int state);

	private:
		friend class AInteriorPath;

		AInteriorPath* m_pPath = nullptr;
		float m_fTime = 0.0f; // in the path's animation
		float m_fSpecialTime = 0.0f;
		signed char m_iSpecialState = 0; // the original leaves it unset
		signed char m_iNetwork = -1;     // of the path, while a game is loaded; -1 for none
		signed char m_iPath = -1;
		unsigned char m_uiFlags = 0;
		unsigned short m_uiKeyHint = 0; // see TSkeleton::GetBoneTransformLocal
	};

	AInteriorPath();
	~AInteriorPath() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	// Also adds the path to the exits it starts and ends at, and moves them there.
	virtual void Create(AUnitBuilding& building, AInteriorPathData* data);

	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data);

	bool IsPathAvailable(AUnitBuilding& building, AUnit& unit, AUserData& user);  // now
	bool IsNetworkAllowed(AUnitBuilding& building, AUnit& unit, AUserData& user); // up to an end of the network
	void AddUser(AUnitBuilding& building, AUnit& unit, AUserData& user, float timeLeft);
	void RemoveUser(AUnitBuilding& building, AUnit& unit, AUserData& user);
	// Moves a user; `time` is then what was left at the end of the path.
	void UpdateUser(AUnitBuilding& building, AUnit& unit, AUserData& user, float& time, float speed,
	                Toshi::TVector3& position, Toshi::TVector3& direction);
	void QueueUser(AUnit& unit, AUserData& user);
	bool IsUserAtEnd(AUnitBuilding& building, AUnit& unit, AUserData& user); // and may leave; otherwise it queues
	// Chooses one of the paths that follow; false if none is available.
	bool AcquireNextPath(AUnitBuilding& building, AUnit& unit, AUserData& user, AInteriorPath*& path);
	AInteriorPath* GetLinkedBuildingPath(AUnitBuilding& building, AUnitBuilding& linkedBuilding);

	void GetPathStartPosition(AUnitBuilding& building, Toshi::TVector3& position, Toshi::TVector3& direction);
	void GetPathMidPosition(AUnitBuilding& building, float time, Toshi::TVector3& position, Toshi::TVector3& direction);
	void GetPathEndPosition(AUnitBuilding& building, Toshi::TVector3& position, Toshi::TVector3& direction);

	int GetNumUsers(AUnitBuilding& building);
	bool IsPathNumUsersFull(AUnitBuilding& building);
	void ModifyNumUsers(AUnitBuilding& building, int change);

	int GetNetworkIndex();
	int GetNetworkPathNumber(AUnitBuilding& building);
	AInteriorNetworkNames::NetworkTypes GetNetworkType(AUnitBuilding& building);
	int GetEndBuildingExitIndex(); // -1 if it ends inside
	float GetTimeToEnd(AUserData& user);
	float GetTimeFromStart(AUserData& user);
	bool DoesHaveAnimation();
	bool IsAnyNextPaths();
	bool IsConnectedToLinkedBuilding();
	bool IsPathOnGround();
	bool IsDieAtEnd();
	bool IsExitInEmergency();
	bool IsSmoothStart();
	bool IsSmoothEnd();

protected:
	virtual bool IsPathAllowed(AUnit& unit, AUserData& user);
	virtual bool IsPathEntryUnlocked(AUnit& unit, AUserData& user);
	virtual bool IsPathExitUnlocked(AUnit& unit, AUserData& user);
	virtual bool IsPathNonFull(AUnitBuilding& building);
	virtual bool IsPathSpaced(AUnit& unit, AUserData& user); // whether the last user is far enough ahead
	virtual void UnitEnteredPath(AUnit& unit, AUserData& user);
	virtual void UnitExitedPath(AUnit& unit, AUserData& user);
	virtual void UnitEnqueue(AUnit& unit, AUserData& user);
	virtual void UnitDequeue(AUnit& unit, AUserData& user);
	virtual void GetUserPosition(AUnitBuilding& building, AUnit& unit, AUserData& user, Toshi::TVector3& position,
	                             Toshi::TVector3& direction);

	// The unit and user can be null; some paths turn the unit too.
	void GetPathPosition(AUnitBuilding& building, float time, Toshi::TVector3& position, Toshi::TVector3& direction,
	                     AUnit* unit, AUserData* user);
	static void TSTDCALL RotateVectorForBuildingFacing(AUnitBuilding& building, Toshi::TVector3& vector);
	bool IsUserAtQueueHead(AUnit& unit);

	AInteriorPathData* m_pData = nullptr; // the original leaves it unset

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	bool IsPathStartAnimationUnlocked(AUnitBuilding& building, AUnit& unit);
	bool IsPathEndAnimationUnlocked(AUnitBuilding& building, AUnit& unit);
	void PathStartAnimation(AUnitBuilding& building, AUnit& unit);
	void PathEndAnimation(AUnitBuilding& building, AUnit& unit);
	void GetFakePathPosition(AUnitBuilding& building, Toshi::TVector3& position, Toshi::TVector3& direction);

	unsigned char m_uiNumUsers = 0;
	float m_fSpacedTime = 0.0f;                  // when the next user may enter
	float m_fQueueStop = Toshi::TMath::MAXFLOAT; // where the next user has to stop; negative if the queue is full
	Toshi::TManagedPtr<AUnitProxy> m_pQueueHead;
};

JPOG_ASSERT_SIZE(AInteriorPath, 0x18);
JPOG_ASSERT_SIZE(AInteriorPath::AUserData, 0x14);
