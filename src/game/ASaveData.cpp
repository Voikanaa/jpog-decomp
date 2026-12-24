#include "game/ASaveData.h"

#include "game/ParkState.h"
#include "ppropertyparser/PPropertyReader.h"
#include "ppropertyparser/PPropertyWriter.h"
#include "toshi/kernel/file/TNullFile.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <initializer_list>
#include <vector>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TDateTime;
using Toshi::TFile;
using Toshi::TLString;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TPWString;
using Toshi::TQuaternion;
using Toshi::TSystem;
using Toshi::TVector2;
using Toshi::TVector3;
using Toshi::TWString;

JPOG_DEFINE_CLASS_WITH_VERSION(ASaveData, TObject, 0x10001)

const TCString ASaveData::sm_szDefaultSavegameDirectory("Data/SaveGame");
const TCString ASaveData::sm_szDefaultSavegameFileName("Save");
const TCString ASaveData::sm_szDefaultMissionDirectory("Data/Missions/Islands");
const TCString ASaveData::sm_szDefaultMissionFileName("Mis");
const int ASaveData::sm_ciMaxBinarySubFiles = 3;
const int ASaveData::sm_ciMaxStringLength = 255;

bool ASaveData::sm_bInitialisedStatics = false;
TPCString ASaveData::sm_psHeaderBlockName;
TPCString ASaveData::sm_psClassBlockName;
TPCString ASaveData::sm_psDataBlockName;
TPCString ASaveData::sm_psOurHeader;
TPCString ASaveData::sm_psOurVersion;
TPCString ASaveData::sm_psName;
TPCString ASaveData::sm_psVersion;
TPCString ASaveData::sm_psPlayerMoney;
TPCString ASaveData::sm_psGameYear;
TPCString ASaveData::sm_psGameMonth;
TPCString ASaveData::sm_psParkRating;
TPCString ASaveData::sm_psSaveName;
TPCString ASaveData::sm_psLocalTime1;
TPCString ASaveData::sm_psLocalTime2;
TPCString ASaveData::sm_psFreePlay;
TPCString ASaveData::sm_psNumBinarySubFiles;

namespace
{

constexpr unsigned int READ = 1;
constexpr unsigned int CREATE = 10;
constexpr unsigned int CREATE_SUB_FILE = 12;

int s_iNumObjects = 0; // of ASaveData

TPCString Pooled(const char* text)
{
	return TSystem::GetCStringPool()->Get(text);
}

template <class T> bool Read(TFile* file, T& value)
{
	return file->Read(&value, sizeof(T)) == static_cast<int>(sizeof(T));
}

template <class T> void Write(TFile* file, const T& value)
{
	file->Write(&value, sizeof(T));
}

// Reads a string of `size` bytes and ends it with a zero. The original reads into a buffer of 256 characters without
// checking the size, so a damaged file could overwrite its memory.
template <class T> bool ReadText(TFile* file, int size, std::vector<T>& text)
{
	if (size < 0 || size > file->GetSize() - file->Tell())
		return false;
	const std::size_t count = static_cast<std::size_t>(size) / sizeof(T);
	text.assign(count + 1, T());
	std::vector<unsigned char> bytes(static_cast<std::size_t>(size) + 1);
	if (size != 0 && file->Read(bytes.data(), size) != size)
		return false;
	TSystem::MemCopy(text.data(), bytes.data(), static_cast<unsigned int>(count * sizeof(T)));
	return true;
}

void WriteText(TFile* file, const TCString& text)
{
	const int length = text.Length();
	Write(file, length);
	file->Write(text.GetString(0), length);
}

// Arrays in binary files start with their size. The original trusts it and could write past the end of `values`.
template <class T> bool ReadArray(TFile* file, T* values, int maxCount, int& count)
{
	if (!Read(file, count) || count < 0 || count > maxCount)
		return false;
	const int size = count * static_cast<int>(sizeof(T));
	return size == 0 || file->Read(values, size) == size;
}

template <class T> void WriteArray(TFile* file, const T* values, int count)
{
	Write(file, count);
	file->Write(values, count * static_cast<int>(sizeof(T)));
}

// The elements of an array in a text file. The original doesn't check whether there are enough.
template <class T, class Get> bool ReadElements(const PPropertyValue& value, T* elements, int count, const Get& get)
{
	const PPropertyValueArray* array = value.GetArray();
	if (array == nullptr || array->GetValues().GetNumElements() < count)
		return false;
	for (int i = 0; i < count; ++i)
		elements[i] = get(array->GetValues()[i]);
	return true;
}

template <class T> void PutElements(PProperties* properties, const char* name, const T* elements, int count)
{
	auto* array = new PPropertyValueArray(count);
	array->GetValues().Clear();
	for (int i = 0; i < count; ++i)
		array->GetValues().Push(PPropertyValue(elements[i]));
	properties->PutProperty(Pooled(name), PPropertyValue(array));
}

template <class T> void Release(T*& object)
{
	delete object;
	object = nullptr;
}

// Callbacks of TClass::RecurseTree for the versions of all classes.

bool TSTDCALL CountClass(TClass*, void* count)
{
	if (count != nullptr)
		++*static_cast<int*>(count);
	return true;
}

bool TSTDCALL PutClassVersion(TClass* type, void* properties)
{
	if (properties != nullptr)
		static_cast<PProperties*>(properties)->PutProperty(Pooled(type->GetName()), PPropertyValue(type->GetVersion()));
	return true;
}

bool TSTDCALL WriteClassVersion(TClass* type, void* file)
{
	if (file != nullptr)
	{
		WriteText(static_cast<TFile*>(file), TCString(type->GetName()));
		Write(static_cast<TFile*>(file), type->GetVersion());
	}
	return true;
}

// The numbers of the types of PPropertyValue in binary files.
enum SavedType : int
{
	SAVED_INT,
	SAVED_UINT32,
	SAVED_FLOAT,
	SAVED_BOOL,
	SAVED_CSTRING,
	SAVED_LSTRING,
	SAVED_UNKNOWN
};

SavedType GetSavedType(const TClass* type)
{
	if (type == PPropertyValue::TYPE_INT)
		return SAVED_INT;
	if (type == PPropertyValue::TYPE_UINT32)
		return SAVED_UINT32;
	if (type == PPropertyValue::TYPE_FLOAT)
		return SAVED_FLOAT;
	if (type == PPropertyValue::TYPE_BOOL)
		return SAVED_BOOL;
	if (type == PPropertyValue::TYPE_TPCSTRING)
		return SAVED_CSTRING;
	if (type == PPropertyValue::TYPE_TLSTRING)
		return SAVED_LSTRING;
	return SAVED_UNKNOWN;
}

} // namespace

namespace jpog
{

struct SaveDataHelpers
{
	static void InitialiseNames()
	{
		if (ASaveData::sm_bInitialisedStatics)
			return;
		ASaveData::sm_psHeaderBlockName = Pooled("Header");
		ASaveData::sm_psClassBlockName = Pooled("Class");
		ASaveData::sm_psDataBlockName = Pooled("Data");
		ASaveData::sm_psOurHeader = Pooled("SIMJPsave");
		ASaveData::sm_psOurVersion = Pooled("00.10.00C");
		ASaveData::sm_psName = Pooled("Name");
		ASaveData::sm_psVersion = Pooled("Version");
		ASaveData::sm_psPlayerMoney = Pooled("PlayerMoney");
		ASaveData::sm_psGameYear = Pooled("GameYear");
		ASaveData::sm_psGameMonth = Pooled("GameMonth");
		ASaveData::sm_psParkRating = Pooled("ParkRating");
		ASaveData::sm_psSaveName = Pooled("SaveName");
		ASaveData::sm_psLocalTime1 = Pooled("LocalTime1");
		ASaveData::sm_psLocalTime2 = Pooled("LocalTime2");
		ASaveData::sm_psFreePlay = Pooled("Free Play");
		ASaveData::sm_psNumBinarySubFiles = Pooled("NumBinarySubFiles");
		ASaveData::sm_bInitialisedStatics = true;
	}

	// When the last save object goes: the kernel deletes its strings when it ends, even those still in use.
	static void ReleaseNames()
	{
		for (TPCString* name :
		     {&ASaveData::sm_psHeaderBlockName, &ASaveData::sm_psClassBlockName, &ASaveData::sm_psDataBlockName,
		      &ASaveData::sm_psOurHeader, &ASaveData::sm_psOurVersion, &ASaveData::sm_psName, &ASaveData::sm_psVersion,
		      &ASaveData::sm_psPlayerMoney, &ASaveData::sm_psGameYear, &ASaveData::sm_psGameMonth,
		      &ASaveData::sm_psParkRating, &ASaveData::sm_psSaveName, &ASaveData::sm_psLocalTime1,
		      &ASaveData::sm_psLocalTime2, &ASaveData::sm_psFreePlay, &ASaveData::sm_psNumBinarySubFiles})
			*name = TPCString();
		ASaveData::sm_bInitialisedStatics = false;
	}

	static void Advance(ASaveData& data)
	{
		if (data.m_oNext.Get() != nullptr)
			++data.m_oNext;
	}

	// Begins to read a set of properties. EndSubSection goes back to `outer`.
	static void Enter(ASaveData& data, PProperties* outer, PProperties* inner)
	{
		auto* position = new SavePosition();
		position->m_pSubSection = outer;
		position->m_oProperty = data.m_oNext;
		data.m_oPositions.InsertHead(position);
		if (inner != nullptr)
			data.m_oNext = inner->Begin();
	}

	// The next value of a text file, or null at the end of the sub-section, where the original reads past it.
	static const PPropertyValue* Next(ASaveData& data)
	{
		if (data.IsEndOfSubSection())
			return nullptr;
		const PPropertyValue* value = data.m_oNext->GetValue();
		Advance(data);
		return value;
	}
};

} // namespace jpog

using jpog::SaveDataHelpers;

ASaveData::ASaveData(bool text)
    : m_eType(SAVEFILE_BINARY), m_eMode(MODE_CLOSED), m_bHasClassVersions(false), m_iUnused1(-1), m_iUnused2(-1),
      m_iNumSubFiles(0), m_pWriter(nullptr), m_pReader(nullptr), m_pHeader(nullptr), m_pClassVersions(nullptr),
      m_pData(nullptr), m_pSubSection(nullptr), m_bText(text), m_oClassVersions(10), m_pNullFile(nullptr),
      m_pFile(nullptr), m_iHeaderYear(0), m_iHeaderMonth(0), m_iHeaderMoney(0), m_fHeaderRating(0.0f), m_oHeaderDate(),
      m_iSaveSize(0), m_iUnknownA4(0), m_iUnknownA8(0), m_iUnknownAC(0), m_bUnknownB0(false),
      m_eLastError(SAVEDATA_ERROR_NONE)
{
	++s_iNumObjects;
}

ASaveData::~ASaveData()
{
	Destroy();
	if (--s_iNumObjects == 0)
		SaveDataHelpers::ReleaseNames();
}

bool ASaveData::Open(const TCString& directory, const TCString& fileName, const TWString& displayName)
{
	SaveDataHelpers::InitialiseNames();
	m_eLastError = SAVEDATA_ERROR_NONE;
	m_eType = m_bText ? SAVEFILE_TEXT : SAVEFILE_BINARY;
	m_bHasClassVersions = true;
	m_oDirectory = directory;
	m_oFileName = fileName;
	m_oDisplayName = displayName;
	m_iNumSubFiles = 0;
	m_eMode = MODE_READ;
	const TCString path = CreateFullFileName(m_oDirectory, m_oFileName, -1);
	if (m_eType == SAVEFILE_BINARY)
	{
		m_pFile = TFile::Create(path, READ);
		if (m_pFile == nullptr)
			return false;
	}
	else
	{
		m_pReader = new PPropertyReader();
		m_pReader->SetAssertOnError(false);
		if (!m_pReader->Open(path)) // the reader is deleted later
			return false;
		TPCString block;
		if (!m_pReader->LoadBlockHeader(block) || block != sm_psHeaderBlockName)
		{
			Release(m_pReader);
			return false;
		}
		m_pHeader = m_pReader->LoadPropertyBlock();
	}
	ReadHeaderBlock();
	return true;
}

bool ASaveData::CreateNew(const TCString& directory, const TCString& fileName, const TWString& displayName,
                          SAVEFILE_TYPE type)
{
	SaveDataHelpers::InitialiseNames();
	m_eLastError = SAVEDATA_ERROR_NONE;
	m_eType = type;
	m_bHasClassVersions = true;
	m_oDirectory = directory;
	m_oFileName = fileName;
	m_oDisplayName = displayName;
	m_eMode = MODE_WRITE;
	m_iNumSubFiles = 0;
	const TCString path = CreateFullFileName(m_oDirectory, m_oFileName, -1);
	if (m_eType != SAVEFILE_TEXT)
	{
		m_pFile = TFile::Create(path, CREATE);
		if (m_pFile == nullptr)
			return false;
		WriteHeaderBlock();
		WriteClassBlock();
		return true;
	}
	m_pWriter = new PPropertyWriter();
	m_pHeader = new PProperties();
	m_pClassVersions = new PProperties();
	m_pData = new PProperties();
	m_pWriter->PrintUnsignedAsHex(false);
	WriteHeaderBlock();
	WriteClassBlock();
	m_pSubSection = m_pData;
	SaveDataHelpers::Enter(*this, nullptr, m_pData);
	if (!m_pWriter->Open(TWString(path)))
	{
		Release(m_pHeader);
		Release(m_pClassVersions);
		Release(m_pData);
		Release(m_pWriter);
		return false;
	}
	return true;
}

bool ASaveData::CreateNull(int unused1, int unused2, const TCString& fileName)
{
	SaveDataHelpers::InitialiseNames(); // missing in the original, which would write empty versions if this came first
	m_oDirectory = "";
	m_oFileName = fileName;
	m_iUnused1 = unused1;
	m_iUnused2 = unused2;
	m_eMode = MODE_WRITE;
	m_iNumSubFiles = 0;
	const TCString path = CreateFullFileName(m_oDirectory, m_oFileName, -1);
	m_eType = SAVEFILE_BINARY;
	m_bHasClassVersions = true;
	m_pNullFile = Toshi::TNullFileSystem::GetNullFileSystem()->CreateFile(path, CREATE_SUB_FILE);
	if (m_pNullFile == nullptr)
		return false;
	m_pFile = m_pNullFile;
	WriteHeaderBlock();
	WriteClassBlock();
	return true;
}

void ASaveData::Destroy()
{
	if (m_eType == SAVEFILE_TEXT)
	{
		m_eMode = MODE_CLOSED;
		const bool isWritten = m_pWriter != nullptr && m_pWriter->IsFileValid();
		if (isWritten)
		{
			m_pWriter->PutBlockHeader(sm_psHeaderBlockName);
			if (m_pHeader != nullptr)
			{
				m_pHeader->PutProperty(sm_psNumBinarySubFiles, PPropertyValue(m_iNumSubFiles));
				m_pWriter->PutPropertyBlock(m_pHeader);
			}
			if (m_pClassVersions != nullptr)
			{
				m_pWriter->PutBlockHeader(sm_psClassBlockName);
				m_pWriter->PutPropertyBlock(m_pClassVersions);
			}
			m_pWriter->PutBlockHeader(sm_psDataBlockName);
			m_pWriter->PutPropertyBlock(m_pData);
			m_pWriter->Close();
		}
		Release(m_pHeader);
		Release(m_pClassVersions);
		Release(m_pData);
		Release(m_pReader);
		Release(m_pWriter);
		// The original keeps pointers into the deleted values.
		m_pSubSection = nullptr;
		m_oNext = {};
		m_oPositions.DeleteAll();
		if (isWritten)
			return;
	}
	else if (m_pFile != nullptr)
	{
		// The original reads the size after it has destroyed the file, and again when it is destroyed twice.
		if (m_pNullFile != nullptr)
		{
			m_iNumSubFiles = 0;
			AddSaveSize(m_pNullFile);
		}
		TFile::Destroy(m_pFile);
		m_pFile = nullptr;
	}
	m_oDisplayName = "";
	m_oFileName = "";
	m_oDirectory = "";
	m_oHeaderName = "";
	m_oClassVersions = Toshi::TSortedArray<jpog::SavedClassVersion, jpog::SavedClassNameComparator>(10);
	m_eLastError = SAVEDATA_ERROR_NONE;
}

bool ASaveData::Serialise()
{
	StartSubSection("ARootTask");
	jpog::SerialiseRootTask(*this);
	EndSubSection("ARootTask");
	return true;
}

bool ASaveData::Deserialise()
{
	if (m_eType == SAVEFILE_TEXT)
	{
		TPCString block; // not checked
		m_pReader->LoadBlockHeader(block);
		m_pClassVersions = m_pReader->LoadPropertyBlock();
		ReadClassBlock();
		m_pReader->LoadBlockHeader(block);
		m_pData = m_pReader->LoadPropertyBlock();
		if (m_pData == nullptr) // a crash in the original
			return false;
		m_pSubSection = m_pData;
		SaveDataHelpers::Enter(*this, nullptr, m_pData);
	}
	else if (m_bHasClassVersions)
		ReadClassBlock();
	StartSubSection("ARootTask");
	jpog::DeserialiseRootTask(*this);
	EndSubSection("ARootTask");
	return true;
}

bool ASaveData::WriteHeaderBlock()
{
	const jpog::ParkSummary park = jpog::GetParkSummary();
	const TPCString saveName = park.missionName == TPCString() ? Pooled("Mission_ParkName") : park.missionName;
	TDateTime now;
	TSystem::GetLocalTime(now);
	unsigned int date = 0;
	unsigned int time = 0;
	now.Pack(date, time);
	if (m_eType == SAVEFILE_TEXT)
	{
		m_pHeader->PutProperty(sm_psName, PPropertyValue(Pooled(TCString(m_oDisplayName).GetString(0))));
		m_pHeader->PutProperty(sm_psVersion, PPropertyValue(sm_psOurVersion));
		m_pHeader->PutProperty(sm_psPlayerMoney, PPropertyValue(park.money));
		m_pHeader->PutProperty(sm_psGameYear, PPropertyValue(park.year));
		m_pHeader->PutProperty(sm_psGameMonth, PPropertyValue(park.month));
		m_pHeader->PutProperty(sm_psParkRating, PPropertyValue(park.rating));
		m_pHeader->PutProperty(sm_psSaveName, PPropertyValue(saveName));
		m_pHeader->PutProperty(sm_psLocalTime1, PPropertyValue(date));
		m_pHeader->PutProperty(sm_psLocalTime2, PPropertyValue(time));
		return true;
	}
	PutValue("Name", m_oDisplayName);
	PutValue("Version", sm_psOurVersion);
	PutValue("PlayerMoney", park.money);
	PutValue("GameYear", park.year);
	PutValue("GameMonth", park.month);
	PutValue("ParkRating", park.rating);
	PutValue("SaveName", saveName);
	PutValue("LocalTime1", date);
	PutValue("LocalTime2", time);
	return true;
}

bool ASaveData::ReadHeaderBlock()
{
	if (m_eType == SAVEFILE_TEXT)
		return true; // the getters read m_pHeader
	TCString version;
	if (!GetValue("Name", m_oHeaderName) || !GetValue("Version", version))
		return false;
	if (version.Length() > 7)
		m_bHasClassVersions = version.GetString(0)[8] == 'C';
	unsigned int date = 0;
	unsigned int time = 0;
	if (!GetValue("PlayerMoney", m_iHeaderMoney) || !GetValue("GameYear", m_iHeaderYear) ||
	    !GetValue("GameMonth", m_iHeaderMonth) || !GetValue("ParkRating", m_fHeaderRating) ||
	    !GetValue("SaveName", m_oHeaderSaveName) || !GetValue("LocalTime1", date) || !GetValue("LocalTime2", time))
		return false;
	m_oHeaderDate.UnPack(date, time);
	return true;
}

bool ASaveData::WriteClassBlock()
{
	if (m_eType == SAVEFILE_TEXT)
	{
		TObject::m_sClass.RecurseTree(nullptr, nullptr, PutClassVersion, m_pClassVersions);
		return true;
	}
	int count = 0;
	TObject::m_sClass.RecurseTree(nullptr, nullptr, CountClass, &count);
	PutValue(nullptr, count);
	TObject::m_sClass.RecurseTree(nullptr, nullptr, WriteClassVersion, m_pFile);
	return true;
}

bool ASaveData::ReadClassBlock()
{
	if (m_eType == SAVEFILE_TEXT)
	{
		if (m_pClassVersions == nullptr) // a crash in the original
			return true;
		for (auto property = m_pClassVersions->Begin(); property != m_pClassVersions->End(); ++property)
			m_oClassVersions.Insert({property->GetName().GetName(), property->GetValue()->GetUINT32()});
		return true;
	}
	int count = 0;
	GetValue(nullptr, count);
	m_oClassVersions = Toshi::TSortedArray<jpog::SavedClassVersion, jpog::SavedClassNameComparator>(10);
	for (int i = 0; i < count; ++i)
	{
		TPCString name;
		unsigned int version = 0;
		// The original goes on when the file ends, for as many classes as a damaged file says.
		if (!GetValue(nullptr, name) || !GetValue(nullptr, version))
			break;
		m_oClassVersions.Insert({name, version});
	}
	return true;
}

int ASaveData::GetHeaderPlayerMoney() const
{
	if (m_eType != SAVEFILE_TEXT)
		return m_iHeaderMoney;
	const PPropertyValue* value = m_pHeader->GetRequiredProperty(sm_psPlayerMoney, PPropertyValue::TYPE_INT);
	return value == nullptr ? 0 : value->GetInteger();
}

int ASaveData::GetHeaderGameYear() const
{
	if (m_eType != SAVEFILE_TEXT)
		return m_iHeaderYear;
	const PPropertyValue* value = m_pHeader->GetRequiredProperty(sm_psGameYear, PPropertyValue::TYPE_INT);
	return value == nullptr ? 0 : value->GetInteger();
}

int ASaveData::GetHeaderGameMonth() const
{
	if (m_eType != SAVEFILE_TEXT)
		return m_iHeaderMonth;
	const PPropertyValue* value = m_pHeader->GetRequiredProperty(sm_psGameMonth, PPropertyValue::TYPE_INT);
	return value == nullptr ? 0 : value->GetInteger();
}

float ASaveData::GetHeaderParkRating() const
{
	if (m_eType != SAVEFILE_TEXT)
		return m_fHeaderRating;
	const PPropertyValue* value = m_pHeader->GetRequiredProperty(sm_psParkRating, PPropertyValue::TYPE_FLOAT);
	return value == nullptr ? 0.0f : value->GetFloat();
}

TPWString ASaveData::GetHeaderDisplayName() const
{
	if (m_eType != SAVEFILE_TEXT)
		return TSystem::GetWStringPool()->Get(m_oHeaderName);
	const PPropertyValue* value = m_pHeader->GetRequiredProperty(Pooled("Name"), PPropertyValue::TYPE_TPCSTRING);
	if (value == nullptr) // a crash in the original
		return TSystem::GetWStringPool()->Get(TWString());
	return TSystem::GetWStringPool()->Get(TWString(value->GetTPCString().GetCString()));
}

TLString ASaveData::GetHeaderSaveType() const
{
	if (m_eType != SAVEFILE_TEXT)
		return TSystem::GetLocale()->Get(m_oHeaderSaveName);
	const PPropertyValue* value = m_pHeader->GetRequiredProperty(sm_psSaveName, PPropertyValue::TYPE_TPCSTRING);
	if (value == nullptr)
		return TSystem::GetLocale()->Get("");
	return TSystem::GetLocale()->Get(value->GetTPCString());
}

bool ASaveData::GetHeaderSaveDate(TDateTime& date) const
{
	if (m_eType != SAVEFILE_TEXT)
	{
		date = m_oHeaderDate;
		return true;
	}
	const PPropertyValue* value1 = m_pHeader->GetRequiredProperty(sm_psLocalTime1, PPropertyValue::TYPE_UINT32);
	const PPropertyValue* value2 = m_pHeader->GetRequiredProperty(sm_psLocalTime2, PPropertyValue::TYPE_UINT32);
	if (value1 == nullptr || value2 == nullptr)
		return false;
	unsigned int packedDate = value1->GetUINT32();
	unsigned int packedTime = value2->GetUINT32();
	date.UnPack(packedDate, packedTime);
	return true;
}

unsigned int ASaveData::GetClassVersion(const TClass& type)
{
	if (!m_bHasClassVersions)
		return type.GetVersion();
	const int index = m_oClassVersions.Find({Pooled(type.GetName()), 0});
	return index == -1 ? 0 : m_oClassVersions[index].version;
}

unsigned short ASaveData::GetClassVersionMajor(const TClass& type)
{
	return static_cast<unsigned short>(GetClassVersion(type) >> 16);
}

unsigned short ASaveData::GetClassVersionMinor(const TClass& type)
{
	return static_cast<unsigned short>(GetClassVersion(type) & 0xFF);
}

bool ASaveData::IsClassVersionsAvailable() const
{
	return m_bHasClassVersions;
}

bool ASaveData::IsASCII() const
{
	return m_eType == SAVEFILE_TEXT;
}

ASaveData::SAVEFILE_TYPE ASaveData::GetFileType() const
{
	return m_eType;
}

ASaveData::SAVEDATA_ERROR ASaveData::GetLastError()
{
	return m_eLastError;
}

int ASaveData::GetSaveSize() const
{
	return m_iSaveSize;
}

void ASaveData::AddSaveSize(TFile* file)
{
	if (m_pNullFile != nullptr)
		m_iSaveSize += static_cast<Toshi::TNullFile*>(file)->GetBytesWritten();
}

TFile* ASaveData::CreateBinarySubFile(TCString& name)
{
	m_eLastError = SAVEDATA_ERROR_NONE;
	PutValue("SaveDataBinary", Pooled(name.GetString(0)));
	const TCString path = CreateFullFileName(m_oDirectory, m_oFileName, m_iNumSubFiles);
	TFile* file = m_pNullFile == nullptr ? TFile::Create(path, CREATE_SUB_FILE) : nullptr;
	if (file == nullptr) // also when the file can't be created
		file = Toshi::TNullFileSystem::GetNullFileSystem()->CreateFile(name, CREATE_SUB_FILE);
	++m_iNumSubFiles;
	return file;
}

TFile* ASaveData::OpenBinarySubFile(TCString&)
{
	m_eLastError = SAVEDATA_ERROR_NONE;
	TPCString name;
	GetValue("SaveDataBinary", name);
	const TCString path = CreateFullFileName(m_oDirectory, m_oFileName, m_iNumSubFiles);
	++m_iNumSubFiles;
	return TFile::Create(path, READ);
}

void ASaveData::StartSubSection(const char* name)
{
	if (m_eType == SAVEFILE_TEXT)
		m_pSubSection =
		    m_eMode == MODE_WRITE ? CreateSubProperty(m_pSubSection, name) : GetSubProperty(m_pSubSection, name);
}

void ASaveData::StartSubSection(const char* name, unsigned int& index)
{
	if (m_eType == SAVEFILE_TEXT)
		m_pSubSection = m_eMode == MODE_WRITE ? CreateSubProperty(m_pSubSection, name, index)
		                                      : GetSubProperty(m_pSubSection, name, index);
}

void ASaveData::EndSubSection(const char*)
{
	jpog::SavePosition* position = m_oPositions.Begin();
	if (m_eType != SAVEFILE_TEXT || position == m_oPositions.End())
		return;
	m_pSubSection = position->m_pSubSection;
	m_oNext = position->m_oProperty;
	m_oPositions.Remove(position);
	delete position;
	SaveDataHelpers::Advance(*this);
}

bool ASaveData::IsEndOfSubSection()
{
	return m_eType == SAVEFILE_TEXT && (m_pSubSection == nullptr || m_oNext == m_pSubSection->End());
}

bool ASaveData::IsLabelValid(const char* name)
{
	if (m_eType != SAVEFILE_TEXT || IsEndOfSubSection())
		return false; // the original doesn't check whether it is a text file
	const PProperties* parent = m_pSubSection->GetParentProperties();
	if (parent != nullptr && m_oNext == parent->End())
		return false;
	return m_oNext->GetName().GetString().GetCString().Compare(name, -1) == 0;
}

void ASaveData::PostFixFileName(TCString& fileName, int number)
{
	if (number >= 0)
		fileName.Format("%s%i", TCString(fileName).GetString(0), number);
}

TCString ASaveData::CreateFullFileName(const TCString& directory, const TCString& fileName, int subFile)
{
	TCString folder(directory);
	const TCString displayName(m_oDisplayName);
	if (!displayName.IsEmpty())
		folder.Format("%s/%s", directory.GetString(0), displayName.GetString(0));
	TCString path;
	if (subFile == -1)
		path.Format("%s/%s.sav", folder.GetString(0), fileName.GetString(0));
	else
		path.Format(subFile < 10 ? "%s/%s.s0%i" : "%s/%s.s%i", folder.GetString(0), fileName.GetString(0), subFile);
	return path;
}

PProperties* ASaveData::CreateSubProperty(PProperties* parent, const char* name)
{
	auto* properties = new PProperties(parent);
	parent->PutProperty(Pooled(name), PPropertyValue(properties));
	SaveDataHelpers::Enter(*this, parent, properties);
	return properties;
}

PProperties* ASaveData::CreateSubProperty(PProperties* parent, const char* name, unsigned int index)
{
	auto* properties = new PProperties(parent);
	parent->PutProperty(Pooled(name), TSystem::GetCStringPool()->Get(static_cast<int>(index)),
	                    PPropertyValue(properties));
	SaveDataHelpers::Enter(*this, parent, properties);
	return properties;
}

PProperties* ASaveData::GetSubProperty(PProperties* parent, const char* name)
{
	TestCurValueLabel(name);
	// Null where the original would crash: there is no such section.
	PProperties* properties = IsEndOfSubSection() ? nullptr : m_oNext->GetValue()->GetProperties();
	SaveDataHelpers::Enter(*this, parent, properties);
	return properties;
}

PProperties* ASaveData::GetSubProperty(PProperties* parent, const char* name, unsigned int& index)
{
	TestCurValueLabel(name, index);
	PProperties* properties = IsEndOfSubSection() ? nullptr : m_oNext->GetValue()->GetProperties();
	SaveDataHelpers::Enter(*this, parent, properties);
	return properties;
}

void ASaveData::TestCurValueLabel(const char*)
{
}

void ASaveData::TestCurValueLabel(const char*, unsigned int& index)
{
	index = 0;
	if (IsEndOfSubSection())
		return;
	const TPCString number = m_oNext->GetName().GetSubName();
	index = static_cast<unsigned int>(std::strtol(number.GetCString().GetString(0), nullptr, 10));
}

const PPropertyValue* ASaveData::GetCurPropertyValue(const char* name)
{
	if (m_eType != SAVEFILE_TEXT)
		return nullptr;
	TestCurValueLabel(name);
	const PPropertyValue* section = SaveDataHelpers::Next(*this);
	const PProperties* properties = section == nullptr ? nullptr : section->GetProperties();
	return properties == nullptr ? nullptr : properties->GetProperty(Pooled(name));
}

bool ASaveData::TransferFile(TFile* from, TFile* to, int bufferSize, unsigned char* buffer)
{
	if (from == nullptr || to == nullptr)
		return false;
	std::vector<unsigned char> ownBuffer;
	if (buffer == nullptr)
	{
		ownBuffer.resize(static_cast<std::size_t>(bufferSize));
		buffer = ownBuffer.data();
	}
	const int size = from->GetSize();
	int written = 0;
	int read;
	do
	{
		read = from->Read(buffer, bufferSize);
		if (read > 0)
			written += to->Write(buffer, read);
	} while (read == bufferSize);
	return written == size;
}

// --- Reading -------------------------------------------------------------------------------------------------------

bool ASaveData::GetValue(const char* name, bool& value)
{
	int number = 0;
	if (!GetValue(name, number))
		return false;
	value = number != 0;
	return true;
}

bool ASaveData::GetValue(const char* name, signed char& value)
{
	int number = 0;
	if (!GetValue(name, number))
		return false;
	value = static_cast<signed char>(number);
	return true;
}

bool ASaveData::GetValue(const char* name, unsigned char& value)
{
	unsigned int number = 0;
	if (!GetValue(name, number))
		return false;
	value = static_cast<unsigned char>(number);
	return true;
}

bool ASaveData::GetValue(const char* name, unsigned short& value)
{
	unsigned int number = 0;
	if (!GetValue(name, number))
		return false;
	value = static_cast<unsigned short>(number);
	return true;
}

bool ASaveData::GetValue(const char* name, int& value)
{
	if (m_eType != SAVEFILE_TEXT)
		return Read(m_pFile, value);
	TestCurValueLabel(name);
	const PPropertyValue* next = SaveDataHelpers::Next(*this);
	if (next == nullptr)
		return false;
	value = next->GetInteger();
	return true;
}

bool ASaveData::GetValue(const char* name, unsigned int& value)
{
	if (m_eType != SAVEFILE_TEXT)
		return Read(m_pFile, value);
	TestCurValueLabel(name);
	const PPropertyValue* next = SaveDataHelpers::Next(*this);
	if (next == nullptr)
		return false;
	value = static_cast<unsigned int>(next->GetInteger());
	return true;
}

bool ASaveData::GetValue(const char* name, float& value)
{
	if (m_eType != SAVEFILE_TEXT)
		return Read(m_pFile, value);
	TestCurValueLabel(name);
	const PPropertyValue* next = SaveDataHelpers::Next(*this);
	if (next == nullptr)
		return false;
	value = next->GetFloat();
	return true;
}

bool ASaveData::GetValue(const char* name, TLString& value)
{
	if (m_eType == SAVEFILE_TEXT)
	{
		TestCurValueLabel(name);
		const PPropertyValue* next = SaveDataHelpers::Next(*this);
		if (next == nullptr)
			return false;
		value = next->GetTLString();
		return true;
	}
	int size = 0;
	if (!Read(m_pFile, size))
		return false;
	if (size < 0) // a numbered text
	{
		int id = 0;
		if (!Read(m_pFile, id))
			return false;
		value = TSystem::GetLocale()->Get(id);
		return true;
	}
	std::vector<char> text;
	if (!ReadText(m_pFile, size, text))
		return false;
	value = TSystem::GetLocale()->Get(text.data());
	return true;
}

bool ASaveData::GetValue(const char* name, TCString& value)
{
	if (m_eType == SAVEFILE_TEXT)
	{
		TestCurValueLabel(name);
		const PPropertyValue* next = SaveDataHelpers::Next(*this);
		if (next == nullptr)
			return false;
		value = next->GetTPCString().GetCString().GetString(0);
		return true;
	}
	int size = 0;
	std::vector<char> text;
	if (!Read(m_pFile, size) || !ReadText(m_pFile, size, text))
		return false;
	value = text.data();
	return true;
}

bool ASaveData::GetValue(const char* name, TPCString& value)
{
	if (m_eType == SAVEFILE_TEXT)
	{
		TestCurValueLabel(name);
		const PPropertyValue* next = SaveDataHelpers::Next(*this);
		if (next == nullptr)
			return false;
		value = next->GetTPCString();
		return true;
	}
	int size = 0;
	std::vector<char> text;
	if (!Read(m_pFile, size) || !ReadText(m_pFile, size, text))
		return false;
	value = Pooled(text.data());
	return true;
}

bool ASaveData::GetValue(const char* name, TWString& value)
{
	if (m_eType == SAVEFILE_TEXT)
	{
		TestCurValueLabel(name);
		const PPropertyValue* next = SaveDataHelpers::Next(*this);
		if (next == nullptr)
			return false;
		value = next->GetTPWString().GetWString().GetString(0);
		return true;
	}
	int size = 0;
	std::vector<unsigned short> text;
	if (!Read(m_pFile, size) || !ReadText(m_pFile, size, text))
		return false;
	value = text.data();
	return true;
}

bool ASaveData::GetValue(const char* name, TPWString& value)
{
	if (m_eType == SAVEFILE_TEXT)
	{
		TestCurValueLabel(name);
		const PPropertyValue* next = SaveDataHelpers::Next(*this);
		if (next == nullptr)
			return false;
		value = next->GetTPWString();
		return true;
	}
	int size = 0;
	std::vector<unsigned short> text;
	if (!Read(m_pFile, size) || !ReadText(m_pFile, size, text))
		return false;
	value = TSystem::GetWStringPool()->Get(text.data());
	return true;
}

bool ASaveData::GetValue(const char* name, TVector2& value)
{
	float values[2];
	if (m_eType == SAVEFILE_TEXT ? !GetValue(name, values, 2) : !Read(m_pFile, values))
		return false;
	value = TVector2(values[0], values[1]);
	return true;
}

bool ASaveData::GetValue(const char* name, TVector3& value)
{
	float values[3];
	if (m_eType == SAVEFILE_TEXT ? !GetValue(name, values, 3) : !Read(m_pFile, values))
		return false;
	value = TVector3(values[0], values[1], values[2]);
	return true;
}

bool ASaveData::GetValue(const char* name, TQuaternion& value)
{
	return GetValue(name, &value.x, 4);
}

bool ASaveData::GetValue(const char* name, PPropertyValue& value)
{
	if (m_eType == SAVEFILE_TEXT)
	{
		TestCurValueLabel(name);
		const PPropertyValue* next = SaveDataHelpers::Next(*this);
		if (next == nullptr)
			return false;
		value = *next;
		return true;
	}
	SavedType type = SAVED_UNKNOWN;
	if (!Read(m_pFile, type))
		return false;
	// The value is 0 or empty if the file ends; the original uses what is on its stack then.
	int integer = 0;
	unsigned int number = 0;
	float real = 0.0f;
	TPCString string;
	TLString localisedString;
	switch (type)
	{
	case SAVED_INT:
		GetValue(nullptr, integer);
		value.SetInteger(integer);
		return true;
	case SAVED_UINT32:
		GetValue(nullptr, number);
		value.SetUINT32(number);
		return true;
	case SAVED_FLOAT:
		GetValue(nullptr, real);
		value.SetFloat(real);
		return true;
	case SAVED_BOOL:
		GetValue(nullptr, integer);
		value.SetBoolean(integer != 0);
		return true;
	case SAVED_CSTRING:
		GetValue(nullptr, string);
		value.SetTPCString(string);
		return true;
	case SAVED_LSTRING:
		GetValue(nullptr, localisedString);
		value.SetTLString(localisedString);
		return true;
	default:
		return false;
	}
}

bool ASaveData::GetValue(const char* name, float* values, int count)
{
	if (count == 0)
		return true;
	int savedCount = 0;
	if (m_eType != SAVEFILE_TEXT)
		return ReadArray(m_pFile, values, count, savedCount);
	TestCurValueLabel(name);
	const PPropertyValue* next = SaveDataHelpers::Next(*this);
	return next != nullptr &&
	       ReadElements(*next, values, count, [](const PPropertyValue& element) { return element.GetFloat(); });
}

bool ASaveData::GetValue(const char* name, int* values, int count)
{
	if (count == 0)
		return true;
	int savedCount = 0;
	if (m_eType != SAVEFILE_TEXT)
		return ReadArray(m_pFile, values, count, savedCount);
	TestCurValueLabel(name);
	const PPropertyValue* next = SaveDataHelpers::Next(*this);
	return next != nullptr &&
	       ReadElements(*next, values, count, [](const PPropertyValue& element) { return element.GetInteger(); });
}

bool ASaveData::GetValue(const char* name, unsigned int* values, int count)
{
	if (count == 0)
		return true;
	int savedCount = 0;
	if (m_eType != SAVEFILE_TEXT)
		return ReadArray(m_pFile, values, count, savedCount);
	TestCurValueLabel(name);
	const PPropertyValue* next = SaveDataHelpers::Next(*this);
	return next != nullptr && ReadElements(*next, values, count, [](const PPropertyValue& element)
	                                       { return static_cast<unsigned int>(element.GetInteger()); });
}

bool ASaveData::GetValue(const char* name, bool* values, int count)
{
	if (count == 0)
		return true;
	int savedCount = 0;
	if (m_eType != SAVEFILE_TEXT)
		return ReadArray(m_pFile, values, count, savedCount);
	TestCurValueLabel(name);
	const PPropertyValue* next = SaveDataHelpers::Next(*this);
	return next != nullptr &&
	       ReadElements(*next, values, count, [](const PPropertyValue& element) { return element.GetBoolean(); });
}

bool ASaveData::GetValue(const char* name, int* values, int maxCount, int& count)
{
	if (maxCount == 0)
		return true;
	if (m_eType != SAVEFILE_TEXT)
		return ReadArray(m_pFile, values, maxCount, count);
	TestCurValueLabel(name);
	const PPropertyValue* next = SaveDataHelpers::Next(*this);
	const PPropertyValueArray* array = next == nullptr ? nullptr : next->GetArray();
	if (array == nullptr)
		return false;
	count = std::min(array->GetValues().GetNumElements(), maxCount);
	for (int i = 0; i < count; ++i)
		values[i] = array->GetValues()[i].GetInteger();
	return true;
}

bool ASaveData::GetValue(const char* name, TPCString* values, int count)
{
	if (count == 0)
		return true;
	if (m_eType == SAVEFILE_TEXT)
	{
		TestCurValueLabel(name);
		const PPropertyValue* next = SaveDataHelpers::Next(*this);
		return next != nullptr &&
		       ReadElements(*next, values, count, [](const PPropertyValue& element) { return element.GetTPCString(); });
	}
	int savedCount = 0; // not used
	if (!Read(m_pFile, savedCount))
		return false;
	for (int i = 0; i < count; ++i)
	{
		if (!GetValue(nullptr, values[i]))
			return false;
	}
	return true;
}

// --- Writing -------------------------------------------------------------------------------------------------------

void ASaveData::PutValue(const char* name, const bool& value)
{
	PutValue(name, static_cast<int>(value));
}

void ASaveData::PutValue(const char* name, const signed char& value)
{
	PutValue(name, static_cast<int>(value));
}

void ASaveData::PutValue(const char* name, const unsigned char& value)
{
	PutValue(name, static_cast<unsigned int>(value));
}

void ASaveData::PutValue(const char* name, const unsigned short& value)
{
	PutValue(name, static_cast<unsigned int>(value));
}

void ASaveData::PutValue(const char* name, const int& value)
{
	if (m_eType == SAVEFILE_TEXT)
	{
		m_pSubSection->PutProperty(Pooled(name), PPropertyValue(value));
		return;
	}
	Write(m_pFile, value);
}

void ASaveData::PutValue(const char* name, const unsigned int& value)
{
	if (m_eType == SAVEFILE_TEXT)
	{
		m_pSubSection->PutProperty(Pooled(name), PPropertyValue(value));
		return;
	}
	Write(m_pFile, value);
}

void ASaveData::PutValue(const char* name, const float& value)
{
	if (m_eType == SAVEFILE_TEXT)
	{
		m_pSubSection->PutProperty(Pooled(name), PPropertyValue(value));
		return;
	}
	Write(m_pFile, value);
}

void ASaveData::PutValue(const char* name, const TLString& value)
{
	if (m_eType == SAVEFILE_TEXT)
	{
		m_pSubSection->PutProperty(Pooled(name), PPropertyValue(value));
		return;
	}
	if (value.m_pString != nullptr && value.m_pString->GetIdentifierInt() != -1)
	{
		Write(m_pFile, -1);
		Write(m_pFile, value.m_pString->GetIdentifierInt());
		return;
	}
	WriteText(m_pFile, value.GetIdentifierString()); // a crash in the original if there is no string
}

void ASaveData::PutValue(const char* name, const TCString& value)
{
	if (m_eType == SAVEFILE_TEXT)
	{
		m_pSubSection->PutProperty(Pooled(name), PPropertyValue(Pooled(value.GetString(0))));
		return;
	}
	WriteText(m_pFile, value);
}

void ASaveData::PutValue(const char* name, const TPCString& value)
{
	if (m_eType == SAVEFILE_TEXT)
	{
		m_pSubSection->PutProperty(Pooled(name), PPropertyValue(value));
		return;
	}
	WriteText(m_pFile, value.GetCString());
}

void ASaveData::PutValue(const char* name, const TWString& value)
{
	if (m_eType == SAVEFILE_TEXT)
	{
		m_pSubSection->PutProperty(Pooled(name), PPropertyValue(TSystem::GetWStringPool()->Get(value.GetString(0))));
		return;
	}
	const int size = value.Length() * 2;
	Write(m_pFile, size);
	m_pFile->Write(value.GetString(0), size);
}

void ASaveData::PutValue(const char* name, const TPWString& value)
{
	if (m_eType == SAVEFILE_TEXT)
	{
		m_pSubSection->PutProperty(Pooled(name), PPropertyValue(value));
		return;
	}
	const int size = value.GetWString().Length() * 2;
	Write(m_pFile, size);
	m_pFile->Write(value.GetWString().GetString(0), size);
}

void ASaveData::PutValue(const char* name, const TVector2& value)
{
	const float values[] = {value.x, value.y};
	if (m_eType == SAVEFILE_TEXT)
		PutElements(m_pSubSection, name, values, 2);
	else
		Write(m_pFile, values);
}

void ASaveData::PutValue(const char* name, const TVector3& value)
{
	const float values[] = {value.x, value.y, value.z};
	if (m_eType == SAVEFILE_TEXT)
		PutElements(m_pSubSection, name, values, 3);
	else
		Write(m_pFile, values);
}

void ASaveData::PutValue(const char* name, const TQuaternion& value)
{
	PutValue(name, &value.x, 4);
}

void ASaveData::PutValue(const char* name, const PPropertyValue& value)
{
	if (m_eType == SAVEFILE_TEXT)
	{
		m_pSubSection->PutProperty(Pooled(name), value);
		return;
	}
	const SavedType type = GetSavedType(value.GetType());
	Write(m_pFile, type);
	switch (type)
	{
	case SAVED_INT:
		PutValue(nullptr, value.GetInteger());
		break;
	case SAVED_UINT32:
		PutValue(nullptr, value.GetUINT32());
		break;
	case SAVED_FLOAT:
		PutValue(nullptr, value.GetFloat());
		break;
	case SAVED_BOOL:
		PutValue(nullptr, value.GetBoolean());
		break;
	case SAVED_CSTRING:
		PutValue(nullptr, value.GetTPCString());
		break;
	case SAVED_LSTRING:
		PutValue(nullptr, value.GetTLString());
		break;
	default:
		break;
	}
}

void ASaveData::PutValue(const char* name, const float* values, int count)
{
	if (count == 0)
		return;
	if (m_eType == SAVEFILE_TEXT)
		PutElements(m_pSubSection, name, values, count);
	else
		WriteArray(m_pFile, values, count);
}

void ASaveData::PutValue(const char* name, const int* values, int count)
{
	if (count == 0)
		return;
	if (m_eType == SAVEFILE_TEXT)
		PutElements(m_pSubSection, name, values, count);
	else
		WriteArray(m_pFile, values, count);
}

void ASaveData::PutValue(const char* name, const unsigned int* values, int count)
{
	if (count == 0)
		return;
	if (m_eType == SAVEFILE_TEXT)
		PutElements(m_pSubSection, name, values, count);
	else
		WriteArray(m_pFile, values, count);
}

void ASaveData::PutValue(const char* name, const bool* values, int count)
{
	if (count == 0)
		return;
	if (m_eType == SAVEFILE_TEXT)
		PutElements(m_pSubSection, name, values, count);
	else
		WriteArray(m_pFile, values, count);
}

void ASaveData::PutValue(const char* name, const TPCString* values, int count)
{
	if (count == 0)
		return;
	if (m_eType == SAVEFILE_TEXT)
	{
		PutElements(m_pSubSection, name, values, count);
		return;
	}
	Write(m_pFile, count);
	for (int i = 0; i < count; ++i)
		PutValue(nullptr, values[i]);
}
