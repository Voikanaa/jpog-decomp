#pragma once

#include "common/abi.h"
#include "game/APathfindingNetwork.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/math/TVector2.h"

#include <vector>

class ASafariPoint;
class ASaveData;
class AUnit;

// The way of a building's safari (SimJP.exe), from its exit to its entrance.
class ASafariNetwork : public APathfindingNetwork
{
public:
	ASafariNetwork();
	ASafariNetwork(const ASafariNetwork&) = delete;
	ASafariNetwork& operator=(const ASafariNetwork&) = delete;
	~ASafariNetwork() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	// These do nothing.
	void Recompute() override;
	void Draw() override;
	void StepRecompute() override;

	virtual bool Serialise(ASaveData& data);
	virtual bool Deserialise(ASaveData& data);

	// Building the way. The directions are as in ASafariPath, which also has the third place.
	bool CreateRoad(Toshi::TVector2& start, Toshi::TVector2& end, Toshi::TVector2&, unsigned int startDirection,
	                unsigned int endDirection, bool isLast); // false if there is no way
	void AddPoint(Toshi::TVector2& position);
	// Gives where the player goes on; false if there is nothing left.
	bool UndoLastSegment(Toshi::TVector2& start, unsigned int& direction);
	void ResetNetwork();
	bool IsNetworkComplete(Toshi::TVector2 start, Toshi::TVector2 end);
	void RefreshTerrainFlags();
	void RenderNetwork();                                 // while it is being built
	void RemoveRoadDecal(unsigned int x, unsigned int z); // nothing: the original has no pictures of the ways any more

	// Only where the way goes straight on. `direction` is that of the way through the fence.
	bool CanPlaceGate(unsigned int x, unsigned int z, Toshi::TVector2 direction);
	// Moves the points on both sides of a new gate into its middle and takes away the one at `position`.
	Toshi::TVector2 ModifyNetworkToFitGate(const Toshi::TVector2& position, const Toshi::TVector2& gatePosition,
	                                       AUnit* gate);

	int GetPathLength();    // in cells
	int GetWaypointCount(); // the number of points
	float GetPathLengthInMeters();
	unsigned int GetLastKnownDir(); // at the end, 99 without a way

	// Driving along it.
	ASafariPoint* GetStartPoint(); // goes back to it
	ASafariPoint* GetNextRoadPoint(bool& isEnd);
	ASafariPoint* GetPreviousPoint(); // or null
	ASafariPoint* GetCurrentPoint();  // or null
	bool IsNextPointEnd();            // there is no next one
	int GetIteratorIndex();

	ASafariPoint* GetRoadPoint(Toshi::TVector2 position, bool); // or null
	ASafariPoint* GetSafariPoint(int index);                    // or null
	ASafariPoint* GetSafariPoint(int index, bool& isEnd);

	static const float s_fMaxLengthScale; // compared to the shortest way

private:
	// What the player has built at once.
	class ASafariUndoNode : public Toshi::TNodeList<ASafariUndoNode>::TNode
	{
	public:
		int m_iNumPoints = 0;
		Toshi::TVector2 m_oStart{0.0f, 0.0f};
		unsigned int m_uiDirection = 0; // at the start
		int m_iNumGates = 0;
	};

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	// These do nothing.
	void AddObstacle(Toshi::TVector2* points, int count, bool) override;
	void AddObstacle(AZone& zone) override;
	void BuildBaseZone() override;

	virtual void RemoveUndoList();
	ASafariUndoNode* GetFreeUndoNode();
	void InsertFreeUndoNode(ASafariUndoNode* node);
	void AddGateToUndoList(const Toshi::TVector2& position);

	bool ValidatePoint(Toshi::TVector2& position);                     // not in deep water
	ASafariPoint* CreateRoadPoint(Toshi::TVector2& position, bool);    // null if the last one is there
	void AddSegment(Toshi::TVector2& start, Toshi::TVector2& end);     // only its ends
	void RemoveTrees(Toshi::TVector2& start, Toshi::TVector2& end);    // nothing
	bool CompareAxis(ASafariPoint* a, ASafariPoint* b, bool isAlongX); // both are on a line in this direction
	void CreateAllSegments();                                          // the pictures between the points
	void RemoveAllSegments();                                          // nothing

	Toshi::TNodeList<ASafariPoint> m_oPoints;
	Toshi::TNodeList<ASafariPoint> m_oFreePoints; // they keep some flags, as in the original
	Toshi::TNodeList<ASafariUndoNode> m_oUndo;
	Toshi::TNodeList<ASafariUndoNode> m_oFreeUndo;
	std::vector<Toshi::TVector2> m_aUndoGates;
	unsigned int m_uiLastDirection;
	ASafariPoint* m_pCurrent; // End() behind the last one
	int m_iCurrentIndex;
	bool m_bIsComplete;
	int m_iLength;
};
