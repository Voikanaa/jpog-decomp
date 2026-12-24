#pragma once

#include "game/AFossilHuntRegion.h"

#include <memory>

namespace Toshi
{
class TGUITextureSection;
} // namespace Toshi

class AFossilHuntGround;
class AFossilHuntManager;
class ASaveData;
class PProperties;

// One of the places in a hunting ground where teams dig for fossils (SimJP.exe).
class AFossilHuntDigSite : public AFossilHuntRegion
{
public:
	enum LocationType : int // our names, after the names in the game's data
	{
		LOCATION_RIVER,
		LOCATION_PLAINS,
		LOCATION_MOUNTAIN,
		LOCATION_TYPE_COUNT
	};

	explicit AFossilHuntDigSite(AFossilHuntGround* ground);
	~AFossilHuntDigSite() override;

	Toshi::TClass& GetClass() const override;

	AFossilHuntGround* GetHuntGround() const;
	Toshi::TPCString GetName() const;
	LocationType GetLocationType() const;
	Toshi::TGUITextureSection* GetDigTexture() const;

	// More teams dig faster.
	void SetAllocatedTeams(int teams);
	int GetAllocatedTeams() const;
	int GetMaxTeams() const;
	void SetDiggingEnabled(bool isEnabled);
	bool IsDiggingEnabled() const;
	bool HaveDug() const;             // whether a team has ever been here
	void ResetDig();                  // starts the next one
	float GetCurrentProgress() const; // from 0 to 1
	float GetCompletionTime() const;  // in seconds of park time

	// What is in the ground, in base pairs of DNA: an amount for each of the ground's species, then one for things to
	// sell. AFossilHuntGround fills it.
	void StartAssignContent(int dinoCount);
	void AssignContent(int dino, int amount);
	void AssignGold(int amount);
	void EndAssignContent();
	int* GetContentRatings();
	float GetQuality() const;
	bool IsExhausted() const;

	bool Load(const Toshi::TPCString& name, PProperties* properties, AFossilHuntManager* manager);
	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data);
	static void TSTDCALL StartDeserialisation();

	static const char* sm_aLocationNames[LOCATION_TYPE_COUNT];
	static const int sm_aLocationStrings[LOCATION_TYPE_COUNT]; // numbers of texts
	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TPCString m_sTextureName;
	Toshi::TGUITextureSection* m_pTexture;
	AFossilHuntGround* m_pGround;
	std::unique_ptr<int[]> m_pContentRatings;
	int m_iNumContentRatings;
	int m_iMaxTeams;
	int m_iAllocatedTeams;
	bool m_bHaveDug;
	float m_fSiteCost; // seconds that one team needs
	float m_fDigStartTime;
	float m_fDigEndTime;
	float m_fDigProgress; // while nobody digs
	LocationType m_eLocationType;
	int m_iGold;
	bool m_bDiggingEnabled;
};

JPOG_ASSERT_SIZE(AFossilHuntDigSite, 0x5C);
