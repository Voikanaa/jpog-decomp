#include "game/ASoundManager.h"

#include "game/AMusicManager.h"
#include "game/AOptions.h"
#include "game/FmodApi.h"
#include "game/GameKernel.h"
#include "game/ParkState.h"
#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyReader.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/math/TRandom.h"

#include <initializer_list>
#include <new>

using namespace Toshi;

TClass ASoundManager::m_sClass("ASoundManager", &TTask::m_sClass, CreateObject, CreateObjectInPlace, InitialiseStatic,
                               DeinitialiseStatic, 0x10000);

using SoundMap = TMap<TPCString, ASound::SFXID, TComparator<TPCString>>;
SoundMap ASoundManager::s_oFileToEnum(SOUND_COUNT);
SoundMap ASoundManager::s_oNameToEnum(SOUND_COUNT);

ASoundManager* ASoundManager::s_pInstance;
TFileSystem* ASoundManager::s_pFileSystem;
ASoundManager::AChannel* ASoundManager::s_aChannels;
ASample* ASoundManager::s_aSamples[SOUND_COUNT];
char ASoundManager::s_aSoundStringBuffer[256];
int ASoundManager::s_iPauseCount;
int ASoundManager::s_iPauseChannel = -1;
bool ASoundManager::s_bUseHardware = true;
const int ASoundManager::s_ciWinHardwareChannels = 16;

#define SFX(number) static_cast<ASound::SFXID>(number)
ASound::SFXID ASoundManager::s_aVoices[8][10] = {
    {SFX(212), SFX(216), SFX(216), SFX(220), SFX(224), SFX(229), SFX(231), SFX(-1), SFX(-1), SFX(-1)},
    {SFX(243), SFX(250), SFX(250), SFX(258), SFX(263), SFX(264), SFX(272), SFX(-1), SFX(267), SFX(269)},
    {SFX(289), SFX(293), SFX(293), SFX(297), SFX(302), SFX(306), SFX(309), SFX(-1), SFX(306), SFX(307)},
    {SFX(317), SFX(321), SFX(321), SFX(325), SFX(329), SFX(325), SFX(-1), SFX(-1), SFX(-1), SFX(-1)},
    {SFX(492), SFX(496), SFX(496), SFX(500), SFX(501), SFX(500), SFX(-1), SFX(-1), SFX(-1), SFX(-1)},
    {SFX(557), SFX(562), SFX(562), SFX(570), SFX(574), SFX(570), SFX(590), SFX(-1), SFX(-1), SFX(-1)},
    {SFX(648), SFX(652), SFX(652), SFX(658), SFX(658), SFX(658), SFX(673), SFX(-1), SFX(683), SFX(664)},
    {SFX(382), SFX(398), SFX(398), SFX(406), SFX(414), SFX(406), SFX(417), SFX(-1), SFX(-1), SFX(-1)},
};
#undef SFX

namespace
{

constexpr int MIX_RATE = 44100;
constexpr int SOFTWARE_CHANNELS = 32;
constexpr int STREAM_BUFFER = 2000; // milliseconds
constexpr int MIX_BUFFER = 100;     // milliseconds
constexpr int FULL_VOLUME = 255;
constexpr float PAN_CENTRE = 127.5f;
constexpr const char* VOICE_DIRECTORY = "Data\\Sound\\Voice";

constexpr const char* SPECIES[] = {"steg",   "camara", "cerato",  "dilopho", "dryo",    "brach",  "raptor",
                                   "spino",  "trex",   "tricera", "acro",    "alberto", "allo",   "anky",
                                   "carcha", "cory",   "edmont",  "galli",   "homalo",  "kentro", "ourano",
                                   "pachy",  "para",   "styrac",  "toro"};

constexpr unsigned int LIST_ANY = 0xFFFFFFF; // the flags that the original looks for files with
constexpr unsigned int LIST_FILES = 1;

const PPropertyValue* Find(const PProperties& properties, const char* name)
{
	return properties.GetProperty(TSystem::GetCStringPool()->Get(name));
}

bool IsNumber(const PPropertyValue* value)
{
	return value != nullptr && (value->IsType(PPropertyValue::TYPE_FLOAT) || value->IsType(PPropertyValue::TYPE_INT));
}

float GetNumber(const PPropertyValue& value)
{
	return value.IsType(PPropertyValue::TYPE_INT) ? static_cast<float>(value.GetInteger()) : value.GetFloat();
}

// What the block doesn't have stays as in the block before.
void ReadSound(const PProperties& block, jpog::SoundConfig& sound)
{
	if (const PPropertyValue* directory = Find(block, "directory"))
		sound.m_sDirectory = directory->GetTPCString();
	if (const PPropertyValue* volume = Find(block, "volume"); IsNumber(volume))
		sound.m_uiVolume = static_cast<unsigned char>(static_cast<int>(GetNumber(*volume) * 255.0f));
	if (const PPropertyValue* distance = Find(block, "mindist"); IsNumber(distance))
		sound.m_fMinDistance = GetNumber(*distance);
	if (const PPropertyValue* distance = Find(block, "maxdist"); IsNumber(distance))
		sound.m_fMaxDistanceSq = GetNumber(*distance) * GetNumber(*distance);
	if (const PPropertyValue* priority = Find(block, "priority"))
		sound.m_uiPriority = static_cast<unsigned char>(priority->GetInteger());
	if (const PPropertyValue* flags = Find(block, "flags"))
	{
		if (flags->IsType(PPropertyValue::TYPE_UINT32))
			sound.m_uiFlags = flags->GetUINT32();
		else if (flags->IsType(PPropertyValue::TYPE_INT))
			sound.m_uiFlags = static_cast<unsigned int>(flags->GetInteger());
	}
	if (const PPropertyValue* count = Find(block, "maxplaying"))
		sound.m_uiMaxPlaying = static_cast<unsigned char>(count->GetInteger());
	if (const PPropertyValue* count = Find(block, "samples"))
		sound.m_uiSamples = static_cast<unsigned char>(count->GetInteger());
}

int FindSound(const SoundMap& sounds, const TPCString& name)
{
	const int index = sounds.FindFirst(name);
	return index == -1 ? -1 : sounds[index].second;
}

// Calls `function` with each sample that a section has a file of.
template <class Function>
void ForEachSample(ASample::SAMPLECLASS sampleClass, const char* section, unsigned int flags, Function function)
{
	TFileSystem& files = const_cast<TFileSystem&>(*ASoundManager::GetFileSystem());
	TCString path("Data\\Sound\\");
	path += ASample::GetDirectory(sampleClass);
	path += "\\";
	path += section;
	TCString file;
	const TCString folder = files.MakeInternalPath(path);
	for (bool isFound = files.GetFirstFile(folder, file, flags); isFound; isFound = files.GetNextFile(file, flags))
	{
		TCString name = file.Mid(0, file.Length() - 4);
		name.MakeUpper();
		if (name == "VSSVER")
			continue;
		const TPCString pooled = TSystem::GetCStringPool()->GetOptional(name);
		if (pooled.IsEmpty())
			continue;
		const int sound = FindSound(ASoundManager::s_oFileToEnum, pooled);
		if (sound != -1)
			function(*ASoundManager::GetSample(sound));
	}
}

} // namespace

ASoundManager::ASoundManager()
    : m_oListenerPosition(TVector3::VEC_ZERO), m_oListenerVelocity(TVector3::VEC_ZERO),
      m_oListenerForward(TVector3::VEC_POSZ), m_oListenerUp(TVector3::VEC_NEGY),
      m_pMusicManager(jpog::GetGameKernel()->GetScheduler()->CreateTask(AMusicManager::m_sClass, this))
{
	s_pFileSystem = TFileManager::GetFileManager()->FindFileSystem("local");
	s_pInstance = this;
}

ASoundManager::~ASoundManager()
{
	s_pInstance = nullptr;
}

TClass& ASoundManager::GetClass() const
{
	return m_sClass;
}

bool ASoundManager::OnCreate()
{
	AOptions* options = AOptions::GetOptions();
	m_oOptionLoadListener.Connect(options->GetOptionLoadEmitter(), this, OnOptionLoad, 0);
	DeserialiseOptions(*options);

	if (!s_bUseHardware)
		FSOUND_SetMaxHardwareChannels(0);
	// As in the original, though FMOD wants the size of the mixing buffer and the window before FSOUND_Init.
	FSOUND_Init(MIX_RATE, SOFTWARE_CHANNELS, 0);
	FSOUND_Stream_SetBufferSize(STREAM_BUFFER);
	FSOUND_SetBufferSize(MIX_BUFFER);
	FSOUND_SetHWND(jpog::GetGameWindow());
	FSOUND_SetSFXMasterVolume(FULL_VOLUME);

	const int channels = FSOUND_GetMaxChannels();
	s_aChannels = new AChannel[channels];
	for (int i = 0; i < channels; ++i)
		s_aChannels[i] = {-1, -1, MIX_RATE};
	for (ASample*& sample : s_aSamples)
		sample = nullptr;
	LoadConfig("local:Data/Sound/Sound.ini");
	m_pMusicManager->Create();
	return TTask::OnCreate();
}

// The game's y axis points down, FMOD's up.
bool ASoundManager::OnUpdate(float deltaTime)
{
	ASample::UpdateVoice();
	const float position[] = {m_oListenerPosition.x, -m_oListenerPosition.y, m_oListenerPosition.z};
	const float velocity[] = {m_oListenerVelocity.x, -m_oListenerVelocity.y, m_oListenerVelocity.z};
	FSOUND_3D_Listener_SetAttributes(position, velocity, m_oListenerForward.x, -m_oListenerForward.y,
	                                 m_oListenerForward.z, m_oListenerUp.x, -m_oListenerUp.y, m_oListenerUp.z);
	FSOUND_Update();
	return TTask::OnUpdate(deltaTime);
}

void ASoundManager::OnDestroy()
{
	m_oOptionLoadListener.Disconnect();
	FSOUND_Close(); // frees the samples too
	delete[] s_aChannels;
	s_aChannels = nullptr;
	for (ASample*& sample : s_aSamples)
	{
		delete sample;
		sample = nullptr;
	}
	// The original keeps the names, whose pool goes before they do.
	s_oFileToEnum.Clear();
	s_oNameToEnum.Clear();
	TTask::OnDestroy();
}

void ASoundManager::OnChildDied(const TClass&, const TTask* child)
{
	if (child == m_pMusicManager)
		m_pMusicManager = nullptr;
}

void ASoundManager::OnActivate()
{
	if (m_pMusicManager != nullptr)
		m_pMusicManager->Activate(true);
	TTask::OnActivate();
}

void ASoundManager::OnDeactivate()
{
	TTask::OnDeactivate();
}

bool ASoundManager::LoadConfig(const char* file)
{
	PPropertyReader reader;
	PProperties properties;
	if (!reader.Load(TCString(file), properties))
		return false;
	const TPCString blockName = TSystem::GetCStringPool()->Get("Sound");
	jpog::SoundConfig sound;
	int number = 0;
	for (auto it = properties.Begin(); it != properties.End() && number < SOUND_COUNT; ++it, ++number)
	{
		// Every entry counts, as the sounds are known by their place in the file.
		if (it->GetName().GetName() != blockName)
			continue;
		const PProperties& block = *it->GetValue()->GetProperties();
		sound.m_eSound = static_cast<ASound::SFXID>(number);
		s_oNameToEnum.Insert(it->GetName().GetSubName(), sound.m_eSound);
		if (const PPropertyValue* name = Find(block, "filename"))
		{
			sound.m_sFileName = name->GetTPCString();
			s_oFileToEnum.Insert(sound.m_sFileName, sound.m_eSound);
		}
		ReadSound(block, sound);
		s_aSamples[number] = ASample::Create(sound);
		s_aSamples[number]->m_uiFlags |= ASample::FLAG_UNLOADED;
	}
	return true;
}

bool ASoundManager::LoadSection(ASample::SAMPLECLASS sampleClass, const char* name)
{
	ForEachSample(sampleClass, name, LIST_ANY, [name](ASample& sample) { sample.Load(name); });
	return true;
}

// An original bug: this stops at the first entry, which is the folder itself (".") and not a file. So the sections stay
// loaded.
bool ASoundManager::UnLoadSection(ASample::SAMPLECLASS sampleClass, const char* name)
{
	ForEachSample(sampleClass, name, LIST_FILES,
	              [](ASample& sample)
	              {
		              sample.m_uiFlags |= ASample::FLAG_UNLOADED;
		              sample.Unload();
	              });
	return true;
}

bool ASoundManager::LoadInitialSections()
{
	TRandom random;
	random = jpog::GetGameRandom();
	LoadSection(ASample::CLASS_GUI, "");
	LoadSection(ASample::CLASS_DINO, "Generic");
	LoadSection(ASample::CLASS_WORLD, "Generic");
	TCString section;
	section.Format("World0%d", random.GetInt(1, 5));
	LoadSection(ASample::CLASS_WORLD, section.GetString(0));
	section.Format("People0%d", random.GetInt(1, 3));
	LoadSection(ASample::CLASS_PEOPLE, section.GetString(0));
	return true;
}

bool ASoundManager::UnLoadInGameSections()
{
	for (const char* species : SPECIES)
		UnLoadSection(ASample::CLASS_DINO, species);
	return true;
}

int ASoundManager::PlaySound(int sound)
{
	return PlaySound(sound, 0, 1.0f);
}

int ASoundManager::PlaySound(int sound, unsigned int flags, float volume)
{
	if (sound < 0)
		return -1;
	const ASound::SFXID picked = s_aSamples[sound]->PickSound(sound);
	ASample& sample = *s_aSamples[picked];
	const int channel = sample.Play(flags | FLAG_START_PAUSED);
	if (channel == -1)
		return -1;
	s_aChannels[channel & jpog::CHANNEL_INDEX_MASK] = {picked, channel, sample.GetFrequency()};
	SetVolume(channel, volume);
	if ((flags & FLAG_START_PAUSED) == 0)
		SetPaused(channel, false);
	return channel;
}

int ASoundManager::PlaySound3D(int sound, const TVector3& position)
{
	return PlaySound3D(sound, position, 0, 1.0f);
}

int ASoundManager::PlaySound3D(int sound, const TVector3& position, unsigned int flags, float volume)
{
	if (sound < 0)
		return -1;
	float distanceSq = 0.0f;
	if ((s_aSamples[sound]->m_uiFlags & ASample::FLAG_LOOP) == 0)
		distanceSq = TVector3::DistanceSq(position, m_oListenerPosition);
	if (distanceSq > s_aSamples[sound]->GetMaxDistanceSq())
		return -1;
	const int channel = PlaySound(sound, flags | FLAG_START_PAUSED, volume);
	SetPosition(channel, position);
	if ((flags & FLAG_START_PAUSED) == 0)
		SetPaused(channel, false);
	return channel;
}

int ASoundManager::PlayVoice(VOICE voice, VOICETYPE type)
{
	return PlaySound(s_aVoices[voice][type], 0, 1.0f);
}

bool ASoundManager::StopSound(int channel)
{
	if (channel == -1)
		return true;
	AChannel& info = s_aChannels[channel & jpog::CHANNEL_INDEX_MASK];
	if (info.m_iSound >= 0)
		s_aSamples[info.m_iSound]->Stop();
	FSOUND_StopSound(channel);
	info.m_iSound = -1;
	info.m_iChannel = -1;
	return true;
}

void ASoundManager::StopVoice()
{
	ASample::EndVoice();
	ASample::UpdateVoice();
}

void ASoundManager::StopSounds(ASample::SAMPLECLASS sampleClass)
{
	const int channels = FSOUND_GetMaxChannels();
	for (int i = 0; i < channels; ++i)
	{
		const AChannel& info = s_aChannels[i];
		if (info.m_iSound == -1 || s_aSamples[info.m_iSound]->m_eClass != sampleClass)
			continue;
		s_aSamples[info.m_iSound]->Stop();
		FSOUND_StopSound(info.m_iChannel);
	}
	FSOUND_Update();
}

void ASoundManager::StopAllSounds()
{
	for (ASample* sample : s_aSamples)
		if (sample != nullptr) // the original needs all of them
			sample->Stop();
	const int channels = FSOUND_GetMaxChannels();
	for (int i = 0; i < channels; ++i)
		s_aChannels[i].m_iSound = -1;
	FSOUND_StopSound(FSOUND_ALL);
	FSOUND_Update();
}

int ASoundManager::GetSound(int channel) const
{
	return channel == -1 ? -1 : s_aChannels[channel & jpog::CHANNEL_INDEX_MASK].m_iSound;
}

// Of the first sound if nothing plays there. The original reads past the channels, as it doesn't mask the number.
const TPCString& ASoundManager::GetSampleNameFromChannel(int channel) const
{
	const int sound = channel < 0 ? -1 : s_aChannels[channel & jpog::CHANNEL_INDEX_MASK].m_iSound;
	return s_aSamples[sound == -1 ? 0 : sound]->m_sFileName;
}

bool ASoundManager::SetPosition(int channel, const TVector3& position)
{
	if (GetSound(channel < 0 ? -1 : channel) == -1)
		return false;
	const float place[] = {position.x, -position.y, position.z};
	return FSOUND_3D_SetAttributes(channel, place, nullptr) != 0;
}

bool ASoundManager::SetVelocity(int channel, const TVector3& velocity)
{
	if (GetSound(channel < 0 ? -1 : channel) == -1)
		return false;
	const float speed[] = {velocity.x, -velocity.y, velocity.z};
	return FSOUND_3D_SetAttributes(channel, nullptr, speed) != 0;
}

bool ASoundManager::SetVolume(int channel, float volume)
{
	if (const int sound = GetSound(channel < 0 ? -1 : channel); sound >= 0)
		s_aSamples[sound]->SetVolume(channel, volume);
	return true;
}

float ASoundManager::GetVolume(int channel) const
{
	return channel < 0 ? 0.0f : static_cast<float>(FSOUND_GetVolume(channel)) / 255.0f;
}

bool ASoundManager::SetPaused(int channel, bool isPaused)
{
	if (const int sound = GetSound(channel < 0 ? -1 : channel); sound >= 0)
		s_aSamples[sound]->SetPaused(channel, isPaused);
	return true;
}

bool ASoundManager::GetPaused(int channel) const
{
	return channel >= 0 && FSOUND_GetPaused(channel) != 0;
}

bool ASoundManager::SetPitch(int channel, float pitch)
{
	if (s_iPauseCount > 0 || channel < 0)
		return false;
	const int frequency = s_aChannels[channel & jpog::CHANNEL_INDEX_MASK].m_iFrequency;
	return FSOUND_SetFrequency(channel, static_cast<int>(pitch * static_cast<float>(frequency))) != 0;
}

float ASoundManager::GetPitch(int channel) const
{
	if (channel < 0)
		return 0.0f;
	FSOUND_SAMPLE* sample = FSOUND_GetCurrentSample(channel);
	if (sample == nullptr)
		return 0.0f;
	int frequency = 0;
	FSOUND_Sample_GetDefaults(sample, &frequency, nullptr, nullptr, nullptr);
	return static_cast<float>(FSOUND_GetFrequency(channel)) / static_cast<float>(frequency);
}

bool ASoundManager::SetPan(int channel, float pan)
{
	return channel >= 0 && FSOUND_SetPan(channel, static_cast<int>((pan + 1.0f) * PAN_CENTRE)) != 0;
}

float ASoundManager::GetPan(int channel) const
{
	return channel < 0 ? 0.0f : static_cast<float>(FSOUND_GetPan(channel)) / PAN_CENTRE + -1.0f;
}

void ASoundManager::SetListenerPosition(const TVector3& position)
{
	m_oListenerPosition = position;
}

void ASoundManager::SetListenerVelocity(const TVector3& velocity)
{
	m_oListenerVelocity = velocity;
}

void ASoundManager::SetListenerOrientation(const TVector3& forward, const TVector3& up)
{
	m_oListenerForward = forward;
	m_oListenerUp = up;
}

const TPCString& ASoundManager::GetSampleName(ASound::SFXID sound) const
{
	return s_aSamples[sound]->m_sFileName;
}

float ASoundManager::GetMinDistance(ASound::SFXID sound) const
{
	return s_aSamples[sound]->GetMinDistance();
}

ASample* TSTDCALL ASoundManager::GetSample(int sound)
{
	return s_aSamples[sound];
}

bool TSTDCALL ASoundManager::IsLoopingSample(int sound)
{
	return sound >= 0 && (s_aSamples[sound]->m_uiFlags & ASample::FLAG_LOOP) != 0;
}

int TSTDCALL ASoundManager::FindSampleByFilename(const char* name)
{
	return FindSound(s_oFileToEnum, TSystem::GetCStringPool()->Get(name));
}

int TSTDCALL ASoundManager::FindSampleByEnumName(const char* name)
{
	return FindSound(s_oNameToEnum, TSystem::GetCStringPool()->Get(name));
}

int TSTDCALL ASoundManager::FindSampleByEnumName(const TPCString& name)
{
	return FindSound(s_oNameToEnum, name);
}

// Voices end instead.
void TSTDCALL ASoundManager::Pause(bool withMusic)
{
	if (s_pInstance == nullptr)
		return;
	if (s_iPauseCount == 0)
	{
		const int channels = FSOUND_GetMaxChannels();
		for (int i = 0; i < channels; ++i)
		{
			AChannel& info = s_aChannels[i];
			if (info.m_iSound == -1)
				continue;
			ASample& sample = *s_aSamples[info.m_iSound];
			if (sample.m_eClass == ASample::CLASS_VOICE)
			{
				sample.Stop();
				info.m_iSound = -1;
			}
			else if (sample.m_eClass != ASample::CLASS_GUI)
				FSOUND_SetPaused(info.m_iChannel, 1);
		}
		if (withMusic)
			AMusicManager::GetInstance()->PauseTrack();
	}
	++s_iPauseCount;
}

void TSTDCALL ASoundManager::UnPause(bool withMusic)
{
	if (s_pInstance == nullptr)
		return;
	if (s_iPauseCount > 0)
		--s_iPauseCount;
	if (s_iPauseCount != 0)
		return;
	const int channels = FSOUND_GetMaxChannels();
	for (int i = 0; i < channels; ++i)
	{
		const AChannel& info = s_aChannels[i];
		if (info.m_iSound != -1 && (s_aSamples[info.m_iSound]->m_uiFlags & ASample::FLAG_PAUSED) == 0)
			FSOUND_SetPaused(info.m_iChannel, 0);
	}
	if (withMusic)
		AMusicManager::GetInstance()->ResumeTrack();
}

void TSTDCALL ASoundManager::ResetPause()
{
	s_iPauseCount = 0;
	UnPause(true);
}

// The sounds that play now go back to their own volume.
void TSTDCALL ASoundManager::UpdatePlayingVolumes(ASample::SAMPLECLASS sampleClass)
{
	const int channels = FSOUND_GetMaxChannels();
	for (int i = 0; i < channels; ++i)
	{
		const AChannel& info = s_aChannels[i];
		if (info.m_iSound != -1 && s_aSamples[info.m_iSound]->m_eClass == sampleClass)
			s_aSamples[info.m_iSound]->SetVolume(info.m_iChannel, 1.0f);
	}
}

float TSTDCALL ASoundManager::GetSFXVolume()
{
	return ASample::GetClassVolume(ASample::CLASS_NONE);
}

void TSTDCALL ASoundManager::SetSFXVolume(float volume)
{
	for (const ASample::SAMPLECLASS sampleClass :
	     {ASample::CLASS_NONE, ASample::CLASS_GENERIC, ASample::CLASS_DINO, ASample::CLASS_PEOPLE, ASample::CLASS_GUI})
	{
		ASample::SetClassVolume(sampleClass, volume);
		UpdatePlayingVolumes(sampleClass);
	}
}

float TSTDCALL ASoundManager::GetVoiceVolume()
{
	return ASample::GetClassVolume(ASample::CLASS_VOICE);
}

void TSTDCALL ASoundManager::SetVoiceVolume(float volume)
{
	ASample::SetClassVolume(ASample::CLASS_VOICE, volume);
	UpdatePlayingVolumes(ASample::CLASS_VOICE);
}

float TSTDCALL ASoundManager::GetAmbientVolume()
{
	return ASample::GetClassVolume(ASample::CLASS_WORLD);
}

void TSTDCALL ASoundManager::SetAmbientVolume(float volume)
{
	ASample::SetClassVolume(ASample::CLASS_WORLD, volume);
	UpdatePlayingVolumes(ASample::CLASS_WORLD);
}

bool ASoundManager::SetPanSeparation(float separation)
{
	m_fPanSeparation = separation;
	FSOUND_SetSpeakerMode(separation > 0.0f ? FSOUND_SPEAKERMODE_STEREO : FSOUND_SPEAKERMODE_MONO);
	FSOUND_SetPanSeperation(separation);
	const int channels = FSOUND_GetMaxChannels();
	for (int i = 0; i < channels; ++i)
		FSOUND_SetPan(i, FSOUND_GetPan(i));
	return true;
}

float ASoundManager::GetPanSeparation() const
{
	return m_fPanSeparation;
}

bool TSTDCALL ASoundManager::SetHardwareMode(bool isUsed)
{
	s_bUseHardware = isUsed;
	return true;
}

bool ASoundManager::SerialiseOptions(AOptions& options)
{
	options.PutOption("SFXVolume", GetSFXVolume());
	options.PutOption("AmbientVolume", GetAmbientVolume());
	options.PutOption("VoiceVolume", GetVoiceVolume());
	options.PutOption("PanSeparation", GetPanSeparation());
	options.PutOption("Hardware", s_bUseHardware);
	return true;
}

bool ASoundManager::DeserialiseOptions(AOptions& options)
{
	float sfxVolume = GetSFXVolume();
	float ambientVolume = GetAmbientVolume();
	float voiceVolume = GetVoiceVolume();
	float panSeparation = GetPanSeparation();
	options.GetOption("SFXVolume", sfxVolume);
	options.GetOption("AmbientVolume", ambientVolume);
	options.GetOption("VoiceVolume", voiceVolume);
	options.GetOption("PanSeparation", panSeparation);
	options.GetOption("Hardware", s_bUseHardware);
	SetSFXVolume(sfxVolume);
	SetAmbientVolume(ambientVolume);
	SetVoiceVolume(voiceVolume);
	SetPanSeparation(panSeparation);
	return true;
}

bool TSTDCALL ASoundManager::OnOptionLoad(ASoundManager* manager, AOptions* options, AOptionLoadEvent*)
{
	manager->DeserialiseOptions(*options);
	manager->SerialiseOptions(*options);
	return true;
}

void ASoundManager::SetLocale()
{
	ASample::SetVoiceDirectory(VOICE_DIRECTORY);
}

bool ASoundManager::IsReadyForMovie()
{
	return !ASample::IsVoiceWaiting() && static_cast<AMusicManager*>(m_pMusicManager)->IsReadyForMovie();
}

TObject* TSTDCALL ASoundManager::CreateObject()
{
	return new ASoundManager();
}

TObject* TSTDCALL ASoundManager::CreateObjectInPlace(void* memory)
{
	return memory == nullptr ? nullptr : new (memory) ASoundManager();
}

void TSTDCALL ASoundManager::InitialiseStatic()
{
}

void TSTDCALL ASoundManager::DeinitialiseStatic()
{
}
