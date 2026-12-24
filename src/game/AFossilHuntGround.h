#pragma once

#include "game/ADinoConstants.h"
#include "game/AFossilHuntRegion.h"
#include "toshi/kernel/containers/TArray.h"

namespace Toshi
{
class TGUITextureSection;
} // namespace Toshi

class ADNAItem;
class AFossilHuntDigSite;
class AFossilHuntManager;
class ASaveData;
class PProperties;

// A place on the world map with a few dig sites, where fossils of some species can be found (SimJP.exe).
class AFossilHuntGround : public AFossilHuntRegion
{
public:
	AFossilHuntGround();
	~AFossilHuntGround() override;

	Toshi::TClass& GetClass() const override;

	Toshi::TPCString GetName() const;
	Toshi::TLString GetDescription() const;
	const Toshi::TVector2& GetPosition() const;
	ADinoConstants::Location GetLocation() const;
	ADinoConstants::Period GetPeriod() const;
	Toshi::TGUITextureSection* GetBackground() const;
	Toshi::TNodeList<AFossilHuntRegion>& GetDigSites();

	// Indices of species in the ADinoList.
	Toshi::TArray<int>& GetChosenDinos(); // can be found here
	Toshi::TArray<int>& GetOptionalDinos();
	void AssignOptionalDinosaur(int index); // makes it a chosen one
	void AssignDinosaursToDigSites();

	void UnlockGround();
	bool IsUnlocked() const;
	int GetUnlockCost() const;
	void DisableGround();
	bool IsEnabled() const;
	bool CanEnter() const;
	bool IsLinkedToGroundSet() const; // whether an AFossilHuntGroundSet unlocks it

	bool OnUpdate(float deltaTime);
	void SetDiggingEnabled(bool isEnabled);
	int GetTotalAllocatedTeams() const;
	bool IsExhausted() const;
	// Digs up something, or null; the caller deletes it.
	ADNAItem* ExtractMaterial(AFossilHuntDigSite* site);

	bool Load(const Toshi::TPCString& name, PProperties* properties, AFossilHuntManager* manager);
	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data);
	static void TSTDCALL StartDeserialisation();

	static Toshi::TClass m_sClass;

private:
	bool LoadDinoList(const Toshi::TPCString& name, Toshi::TArray<int>& dinos, PProperties* properties);
	void UndoUnlockGround();
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TPCString m_sTextureName;
	Toshi::TGUITextureSection* m_pBackground;
	ADinoConstants::Period m_ePeriod;
	ADinoConstants::Location m_eLocation;
	Toshi::TLString m_sDescription;
	Toshi::TArray<int> m_aChosenDinos;
	Toshi::TArray<int> m_aOptionalDinos;
	Toshi::TArray<int> m_aAuxiliaryDinos; // found if another ground has them too
	Toshi::TNodeList<AFossilHuntRegion> m_oDigSites;
	bool m_bEnabled;
	bool m_bUnlocked;
	bool m_bLinkedToSet;
	int m_iGold;
	int m_iUnlockCost;
	int m_iMaterialLibrary; // for the models of the species
	Toshi::TPCString m_sMaterialLibraryName;
};

JPOG_ASSERT_SIZE(AFossilHuntGround, 0x88);
