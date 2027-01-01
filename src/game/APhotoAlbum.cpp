#include "game/APhotoAlbum.h"

#include "game/AConstants.h"
#include "game/AGUISystem.h"
#include "game/AParkEventSystem.h"
#include "game/AParkManager.h"
#include "game/APhotoAnalyser.h"
#include "game/APlayerInfo.h"
#include "game/ASaveData.h"
#include "game/ParkState.h"
#include "game/SaveLists.h"
#include "game/StateLink.h"
#include "pguirenderer/PGUITRTextureFactory.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TTextureResource.h"

#include <algorithm>
#include <memory>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TMath;
using Toshi::TNodeList;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TVector2;

JPOG_DEFINE_CLASS_WITH_VERSION(APhotoAlbum::DinoSeen, TObject, 0x10001)
JPOG_DEFINE_CLASS(APhotoAlbum::DinoRequirementNode, TObject)
JPOG_DEFINE_CLASS_WITH_VERSION(APhotoAlbum::APhoto, TObject, 0x10003)
JPOG_DEFINE_CLASS_WITH_VERSION(APhotoAlbum, TObject, 0x20000)

namespace
{

constexpr const char* ANY_SPECIES = "_ignore_type_";

constexpr float ANALYSER_RANGE = 100.0f;
constexpr int BEST_REWARD_SCORE = 400; // gives the most money
constexpr int REWARD_EVENTS[] = {0x8B, 0x8C, 0x8D};
constexpr auto MONEY_REWARD = static_cast<APlayerInfo::MoneyType>(2);

constexpr auto TEXTURE_FACTORY = static_cast<Toshi::TRenderInterface::SYSRESOURCES>(0x12);
constexpr unsigned int PHOTO_SIZE = 128;
constexpr unsigned int TEXTURE_FLAGS = 0x20;

TPCString GetPooled(const TCString& text)
{
	return Toshi::TSystem::GetCStringPool()->Get(text);
}

bool IsSame(const TPCString& pooled, const TCString& text)
{
	return pooled.GetCString().CompareNoCase(text.GetString(0), -1) == 0;
}

void LoadName(ASaveData& data, const char* name, TPCString& value)
{
	TCString text;
	data.GetValue(name, text);
	value = GetPooled(text);
}

} // namespace

bool APhotoAlbum::DinoSeen::Deserialise(ASaveData& data)
{
	LoadName(data, "m_sDinoName", m_sDinoName);
	LoadName(data, "m_sDinoState", m_sDinoState);
	data.GetValue("m_iCount", m_iCount);
	if (data.GetClassVersion(m_sClass) >= 0x10001)
	{
		int state = 0;
		data.GetValue("m_eDinoState", state);
		m_eDinoState = static_cast<DinoImageState>(state);
	}
	return true;
}

bool APhotoAlbum::DinoRequirementNode::Deserialise(ASaveData& data)
{
	LoadName(data, "m_sDinoName", m_sDinoName);
	LoadName(data, "m_sDinoState", m_sDinoState);
	data.GetValue("m_iRequiredCount", m_iRequiredCount);
	data.GetValue("m_iCurrentCount", m_iCurrentCount);
	data.GetValue("m_bRequiresState", m_bRequiresState);
	data.GetValue("m_bRequirementsMet", m_bRequirementsMet);
	return true;
}

APhotoAlbum::APhoto::APhoto() = default;

APhotoAlbum::APhoto::~APhoto()
{
	DestroyTexture();
}

bool APhotoAlbum::APhoto::Deserialise(ASaveData& data)
{
	m_oDinosInScene.DeleteAll();
	data.GetValue("m_fPhotoScore", m_fPhotoScore);
	data.GetValue("m_iPrice", m_iPrice);
	data.GetValue("m_iPhotoID", m_iPhotoID);
	if (data.GetClassVersionMinor(m_sClass) >= 1)
	{
		jpog::LoadList(data, m_oDinosInScene);
		return true;
	}
	int count = 0; // names that are only skipped
	data.GetValue("DinosInScene", count);
	for (int i = 0; i < count; ++i)
	{
		TCString name;
		name.Format("Dino%i", i);
		TCString dinosaur;
		data.GetValue(name.GetString(0), dinosaur);
	}
	return true;
}

void APhotoAlbum::APhoto::CreateTexture(void* pixels)
{
	DestroyTexture();
	auto* factory =
	    static_cast<Toshi::TTextureFactory*>(jpog::GetRenderInterface()->GetSystemResource(TEXTURE_FACTORY));
	m_pTexture =
	    factory->CreateTextureFromMemory(pixels, PHOTO_SIZE * PHOTO_SIZE * 4, TEXTURE_FLAGS, PHOTO_SIZE, PHOTO_SIZE);
	m_iTextureID = AGUISystem::GetGUISystem()->GetTextureFactory()->GetTextureID(m_pTexture);
}

void APhotoAlbum::APhoto::DestroyTexture()
{
	if (m_iTextureID != -1)
	{
		AGUISystem::GetGUISystem()->GetTextureFactory()->DestroyTexture(static_cast<short>(m_iTextureID));
		m_iTextureID = -1;
	}
	if (m_pTexture != nullptr)
	{
		m_pTexture->Invalidate();
		m_pTexture->DestroyResource();
		m_pTexture = nullptr;
	}
}

void APhotoAlbum::APhoto::AddDinosaur(const TCString& species, const TCString& state, DinoImageState imageState)
{
	for (DinoSeen* seen = m_oDinosInScene.Begin(); seen != m_oDinosInScene.End(); seen = seen->Next())
	{
		if (IsSame(seen->m_sDinoName, species) && IsSame(seen->m_sDinoState, state))
		{
			++seen->m_iCount;
			return;
		}
	}
	auto* seen = new DinoSeen;
	seen->m_iCount = 1;
	seen->m_sDinoName = GetPooled(species);
	seen->m_sDinoState = GetPooled(state);
	seen->m_eDinoState = imageState;
	m_oDinosInScene.InsertTail(seen);
}

bool APhotoAlbum::APhoto::HasDinosaur(const TCString& species, int& count)
{
	if (m_oDinosInScene.IsEmpty())
		return false;
	for (DinoSeen* seen = m_oDinosInScene.Begin(); seen != m_oDinosInScene.End(); seen = seen->Next())
	{
		if (IsSame(seen->m_sDinoName, species))
		{
			count = seen->m_iCount; // quirk `album-first-state`: only of the first state
			return true;
		}
	}
	count = -1;
	return false;
}

bool APhotoAlbum::APhoto::HasDinosaur(const TCString& species, const TCString& state, int& count)
{
	const bool isAnySpecies = species.CompareNoCase(ANY_SPECIES, -1) == 0;
	int found = 0;
	for (DinoSeen* seen = m_oDinosInScene.Begin(); seen != m_oDinosInScene.End(); seen = seen->Next())
	{
		if (!IsSame(seen->m_sDinoState, state))
			continue;
		if (isAnySpecies)
			found += seen->m_iCount;
		else if (IsSame(seen->m_sDinoName, species))
		{
			count = seen->m_iCount;
			return true;
		}
	}
	count = found > 0 ? found : -1;
	return found > 0;
}

bool APhotoAlbum::APhoto::HasDinosaur(DinoImageState state, int& count)
{
	count = 0;
	for (DinoSeen* seen = m_oDinosInScene.Begin(); seen != m_oDinosInScene.End(); seen = seen->Next())
	{
		if (seen->m_eDinoState == state)
		{
			count = seen->m_iCount;
			return true;
		}
	}
	return false;
}

APhotoAlbum::APhotoAlbum() : m_pAnalyser(new APhotoAnalyser)
{
	m_pAnalyser->Initiliase(ANALYSER_RANGE, this);
	m_iMaxPhotos = TMath::RoundToInt(AConstants::GetFloatConstant(AConstantTypes::SafariMaxPhotos));
}

APhotoAlbum::~APhotoAlbum()
{
	delete m_pAnalyser;
	FreeCachedPhotoTextures();
	RunScheduledDeletions();
}

bool APhotoAlbum::Create()
{
	m_oStatisticsListener.Connect(&AParkManager::GetParkStats()->GetEventEmitter(), this, OnQuarterlyUpdate, 0);
	return true;
}

bool APhotoAlbum::Serialise(ASaveData& data)
{
	data.StartSubSection("RewardScores");
	data.PutValue("NumElements", m_oRewardScores.GetNumElements());
	for (int i = 0; i < m_oRewardScores.GetNumElements(); ++i)
		data.PutValue("Score", m_oRewardScores[i]);
	data.EndSubSection("RewardScores");
	return true;
}

bool APhotoAlbum::Deserialise(ASaveData& data)
{
	m_oPhotos.DeleteAll();
	m_oRewardScores.Clear();
	m_uiFlags |= FLAG_NOT_CACHED;
	const unsigned int minor = data.GetClassVersionMinor(m_sClass);
	if (data.GetClassVersionMajor(m_sClass) > 1)
	{
		data.StartSubSection("RewardScores");
		int count = 0;
		data.GetValue("NumElements", count);
		for (int i = 0; i < count; ++i)
		{
			int score = 0;
			data.GetValue("Score", score);
			m_oRewardScores.Push(score);
		}
		data.EndSubSection("RewardScores");
	}
	else
	{
		// Older games kept the photos without their pictures. They are read, but not used any more.
		int stored = 0;
		data.GetValue("m_iPhotosStored", stored);
		if (minor < 1)
		{
			// Quirk `album-count`: as many as this album has, not as many as the saved one.
			APhoto photo;
			for (int i = 0; i < m_iPhotosStored; ++i)
			{
				data.StartSubSection(APhoto::m_sClass.GetName());
				photo.Deserialise(data);
				data.EndSubSection(APhoto::m_sClass.GetName());
			}
		}
		else
		{
			TNodeList<APhoto> photos;
			jpog::LoadList(data, photos);
		}
		if (minor >= 2)
		{
			float penalty = 0.0f;
			data.GetValue("m_fPenaltyScore", penalty);
		}
		if (minor >= 3)
		{
			int flags = 0;
			data.GetValue("Flags", flags);
			TNodeList<DinoRequirementNode> requirements;
			jpog::LoadList(data, requirements);
		}
	}
	m_uiFlags |= FLAG_NOT_CACHED | FLAG_SCORE_CHANGED;
	return true;
}

bool APhotoAlbum::CreateNewPhoto(int& photo)
{
	auto* newPhoto = new APhoto;
	m_oPhotos.InsertTail(newPhoto);
	m_iPhotosStored = m_oPhotos.Count();
	photo = m_oPhotos.Count();
	newPhoto->m_iPhotoID = m_oPhotos.Count();
	return true;
}

void APhotoAlbum::AnalyseTakenPhoto(const TVector2& position, const TVector2& direction, const float& fieldOfView)
{
	SetPhotoScore(m_pAnalyser->DeterminePhotoScore(position, direction, fieldOfView), m_oPhotos.Count());
	m_uiFlags |= FLAG_SCORE_CHANGED;
}

void APhotoAlbum::AddDinosaurToCurrentPhoto(const TCString& species, const TCString& state, DinoImageState imageState)
{
	m_oPhotos.Last()->AddDinosaur(species, state, imageState);
}

APhotoAlbum::APhoto* APhotoAlbum::GetCurrentPhoto()
{
	return m_oPhotos.IsEmpty() ? nullptr : m_oPhotos.Last();
}

int APhotoAlbum::PhotoCount()
{
	return m_oPhotos.Count();
}

int APhotoAlbum::MaxPhotoCount()
{
	return m_iMaxPhotos;
}

void APhotoAlbum::SetMaxPhotoCount(const int& count)
{
	m_iMaxPhotos = count;
}

// Quirk `album-score`: the score isn't added up again.
void APhotoAlbum::ResetAlbum(bool isDeletedNow)
{
	if (isDeletedNow)
	{
		m_oPhotos.DeleteAll();
		return;
	}
	while (!m_oPhotos.IsEmpty())
	{
		APhoto* photo = m_oPhotos.Last();
		m_oPhotos.Remove(photo);
		m_oDeletedPhotos.InsertTail(photo);
	}
}

bool APhotoAlbum::ScheduleDeletePhoto(const int& photo)
{
	if (photo <= 0 || photo > m_oPhotos.Count())
		return true;
	APhoto* deleted = GetPhotoFromIndex(photo);
	m_oPhotos.Remove(deleted);
	m_iPhotosStored = m_oPhotos.Count();
	m_oDeletedPhotos.InsertTail(deleted);
	m_uiFlags |= FLAG_SCORE_CHANGED;
	return true;
}

void APhotoAlbum::RunScheduledDeletions()
{
	m_oDeletedPhotos.DeleteAll();
}

void APhotoAlbum::CacheAllPhotosTextures()
{
	m_uiFlags &= ~static_cast<unsigned int>(FLAG_NOT_CACHED);
}

void APhotoAlbum::FreeCachedPhotoTextures()
{
	m_uiFlags |= FLAG_NOT_CACHED;
}

bool APhotoAlbum::TexturesAreCached()
{
	return (m_uiFlags & FLAG_NOT_CACHED) == 0;
}

short APhotoAlbum::GetPhotoTextureID(const int& photo, bool)
{
	if (photo > m_oPhotos.Count() || photo < 1) // the original only checks for -1, and never ends below that
		return static_cast<short>(m_iNoTextureID);
	const APhoto& found = *GetPhotoFromIndex(photo);
	return static_cast<short>(found.m_iPhotoID != -1 ? found.m_iTextureID : m_iNoTextureID);
}

APhotoAlbum::APhoto* APhotoAlbum::GetPhotoFromIndex(const int& photo)
{
	APhoto* found = m_oPhotos.Begin();
	for (int i = 1; i < photo; ++i)
		found = found->Next();
	return found;
}

float APhotoAlbum::GetPhotoCost(const int& photo)
{
	return static_cast<float>(GetPhotoFromIndex(photo)->m_iPrice);
}

void APhotoAlbum::SetPhotoPrice(const int& photo, const int& price)
{
	GetPhotoFromIndex(photo)->m_iPrice = price;
	m_uiFlags |= FLAG_SCORE_CHANGED;
}

float APhotoAlbum::GetPhotoScore(const int& photo)
{
	return GetPhotoFromIndex(photo)->m_fPhotoScore;
}

void APhotoAlbum::SetPhotoScore(const float& score, const int& photo)
{
	GetPhotoFromIndex(photo)->m_fPhotoScore = score;
	m_uiFlags |= FLAG_SCORE_CHANGED;
}

bool APhotoAlbum::IsPhotoMarkedAsSaveable(const int& photo)
{
	return GetPhotoFromIndex(photo)->m_bSaveable;
}

void APhotoAlbum::SetSaveable(const int& photo, bool isSaveable)
{
	GetPhotoFromIndex(photo)->m_bSaveable = isSaveable;
}

int APhotoAlbum::GetAccumulatedPhotoScores()
{
	if (m_uiFlags & FLAG_SCORE_CHANGED)
	{
		m_iAccumulatedScore = 0;
		for (int photo = 1; photo <= m_oPhotos.Count(); ++photo)
			m_iAccumulatedScore += TMath::RoundToInt(GetPhotoCost(photo));
		m_iAccumulatedScore -= TMath::RoundToInt(m_fPenaltyScore);
		m_uiFlags &= ~static_cast<unsigned int>(FLAG_SCORE_CHANGED);
	}
	return m_iAccumulatedScore;
}

void APhotoAlbum::AdjustPenalty(const float& amount, bool isLess)
{
	if (isLess)
		m_fPenaltyScore -= amount;
	else
		m_fPenaltyScore += amount;
	m_uiFlags |= FLAG_SCORE_CHANGED;
}

void APhotoAlbum::ResetPenalty()
{
	m_fPenaltyScore = 0.0f;
	m_uiFlags |= FLAG_SCORE_CHANGED;
}

const float& APhotoAlbum::GetPenalty()
{
	return m_fPenaltyScore;
}

const int& APhotoAlbum::GetObjectiveScore()
{
	return m_iObjectiveScore;
}

void APhotoAlbum::SetObjectiveScore(const int& score)
{
	m_iObjectiveScore = score;
}

void APhotoAlbum::AddPlayerRewardScore(const int& score)
{
	m_oRewardScores.Push(score);
}

bool APhotoAlbum::OnQuarterlyUpdate(APhotoAlbum* album, AParkStatistics*, AParkStatistics::ParkStatisticsEvent*)
{
	album->CheckPhotoReward();
	return true;
}

// The best photo of the quarter wins some money.
void APhotoAlbum::CheckPhotoReward()
{
	int best = 0;
	for (int i = 0; i < m_oRewardScores.GetNumElements(); ++i)
		best = std::max(best, m_oRewardScores[i]);
	const int needed = AConstants::GetIntConstant(AConstantTypes::SafariPhotoRewardScore);
	if (best > needed)
	{
		int score = best;
		TMath::Clip(score, needed, BEST_REWARD_SCORE);
		float part =
		    static_cast<float>(static_cast<double>(score - needed) / static_cast<double>(BEST_REWARD_SCORE - needed));
		TMath::Clip(part, 0.0f, 1.0f);
		const int least = AConstants::GetIntConstant(AConstantTypes::SafariPhotoRewardMinCash);
		const int most = AConstants::GetIntConstant(AConstantTypes::SafariPhotoRewardMaxCash);
		const int money = TMath::RoundToInt(static_cast<float>(
		    static_cast<double>(most - least) * static_cast<double>(part) + static_cast<double>(least)));
		AParkManager::GetPlayerInfo()->EarnProfit(money, MONEY_REWARD);
		const int event = REWARD_EVENTS[jpog::GetGameRandom().GetInt(0, 3)];
		AParkManager::GetParkEventSystem()->AddEvent(event, PPropertyValue(best), PPropertyValue(money), false, 0,
		                                             0.0f);
	}
	m_oRewardScores = Toshi::TArray<int>(10, 0);
}

bool APhotoAlbum::AddPhotoObjective(const TCString& species, const int& count)
{
	auto* requirement = new DinoRequirementNode;
	requirement->m_iRequiredCount = count;
	requirement->m_sDinoName = GetPooled(species);
	m_oRequirements.InsertTail(requirement);
	return true;
}

bool APhotoAlbum::AddPhotoObjective(const TCString& species, const TCString& state, const int& count)
{
	AddPhotoObjective(species, count);
	DinoRequirementNode& requirement = *m_oRequirements.Last();
	requirement.m_sDinoState = GetPooled(state);
	requirement.m_bRequiresState = true;
	return true;
}

bool APhotoAlbum::RemovePhotoObjective(const TCString& species)
{
	for (DinoRequirementNode* node = m_oRequirements.Begin(); node != m_oRequirements.End();)
	{
		DinoRequirementNode* next = node->Next();
		if (IsSame(node->m_sDinoName, species))
		{
			m_oRequirements.Remove(node);
			delete node;
		}
		node = next;
	}
	return true;
}

bool APhotoAlbum::RemovePhotoObjective(const TCString& species, const TCString& state)
{
	for (DinoRequirementNode* node = m_oRequirements.Begin(); node != m_oRequirements.End();)
	{
		DinoRequirementNode* next = node->Next();
		if (IsSame(node->m_sDinoName, species) && IsSame(node->m_sDinoState, state))
		{
			m_oRequirements.Remove(node);
			delete node;
		}
		node = next;
	}
	return true;
}

bool APhotoAlbum::HasMetRequirements()
{
	for (DinoRequirementNode* node = m_oRequirements.Begin(); node != m_oRequirements.End(); node = node->Next())
	{
		int count = 0;
		const TCString& species = node->m_sDinoName.GetCString();
		const bool isTaken = node->m_bRequiresState
		                         ? HasTakenPhotoOfDinosaurType(species, node->m_sDinoState.GetCString(), count)
		                         : HasTakenPhotoOfDinosaurType(species, count, 0, -1);
		if (!isTaken || count < node->m_iRequiredCount)
			return false;
	}
	return true;
}

bool APhotoAlbum::HasTakenPhotoOfDinosaurType(const TCString& species, int& count, int first, int last)
{
	count = 0;
	bool isFound = false;
	int index = 0;
	for (APhoto* photo = m_oPhotos.Begin(); photo != m_oPhotos.End(); photo = photo->Next(), ++index)
	{
		int inPhoto = 0;
		if (index < first || (last != -1 && index > last) || !photo->HasDinosaur(species, inPhoto))
			continue;
		count += inPhoto;
		isFound = true;
	}
	return isFound;
}

bool APhotoAlbum::HasTakenPhotoOfDinosaurType(const TCString& species, const TCString& state, int& count)
{
	count = 0;
	bool isFound = false;
	for (APhoto* photo = m_oPhotos.Begin(); photo != m_oPhotos.End(); photo = photo->Next())
	{
		int inPhoto = 0;
		if (!photo->HasDinosaur(species, state, inPhoto))
			continue;
		count += inPhoto;
		isFound = true;
	}
	return isFound;
}

bool APhotoAlbum::HasTakenPhotoOfDinosaur(DinoImageState state, int& count)
{
	count = 0;
	bool isFound = false;
	for (APhoto* photo = m_oPhotos.Begin(); photo != m_oPhotos.End(); photo = photo->Next())
	{
		int inPhoto = 0;
		if (!photo->HasDinosaur(state, inPhoto))
			continue;
		count += inPhoto;
		isFound = true;
	}
	return isFound;
}

APhotoAnalyser* APhotoAlbum::GetPhotoAnalyser()
{
	return m_pAnalyser;
}

bool APhotoAlbum::IsPhotoAlbumDialogEnabled()
{
	return m_bDialogEnabled;
}

void APhotoAlbum::SetEnablePhotoAlbumDialog(bool isEnabled)
{
	m_bDialogEnabled = isEnabled;
}
