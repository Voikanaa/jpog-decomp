#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "ppropertyparser/PProperties.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/containers/TSortedArray.h"
#include "toshi/kernel/strings/TCStringPool.h"
#include "toshi/kernel/strings/TWStringPool.h"

namespace Toshi
{
class TFile;
class TQuaternion;
class TVector2;
class TVector3;
} // namespace Toshi

class PPropertyReader;
class PPropertyWriter;

namespace jpog
{

struct SavedClassVersion
{
	Toshi::TPCString name;
	unsigned int version;
};

struct SavedClassNameComparator
{
	static int Compare(const SavedClassVersion& a, const SavedClassVersion& b) { return a.name.Compare(b.name); }
};

// Where to go on after a sub-section.
class SavePosition : public Toshi::TNodeList<SavePosition>::TNode
{
public:
	PProperties* m_pSubSection; // not in the original
	Toshi::TQList<PProperties::PProperty>::Iterator m_oProperty;
};

struct SaveDataHelpers; // functions of ASaveData that the original has inline

} // namespace jpog

// A saved game or mission (SimJP.exe): a header, the versions of all classes, and the values that the game's objects
// put one after another. Missions are text files that name each value, in sub-sections; saved games are binary and only
// hold the values, so both must be read in the order in which they were written.
class ASaveData : public Toshi::TObject
{
public:
	enum SAVEFILE_TYPE : int // our names
	{
		SAVEFILE_TEXT,
		SAVEFILE_BINARY
	};
	enum SAVEDATA_ERROR : int
	{
		SAVEDATA_ERROR_NONE // our name; nothing sets another one
	};

	explicit ASaveData(bool text = false); // whether Open expects a text file
	ASaveData(const ASaveData&) = delete;
	ASaveData& operator=(const ASaveData&) = delete;
	~ASaveData() override;

	Toshi::TClass& GetClass() const override;

	// The file is "<directory>/<display name>/<file name>.sav", without the display name if that is empty.
	bool Open(const Toshi::TCString& directory, const Toshi::TCString& fileName, const Toshi::TWString& displayName);
	bool CreateNew(const Toshi::TCString& directory, const Toshi::TCString& fileName,
	               const Toshi::TWString& displayName, SAVEFILE_TYPE type);
	// Writes nothing, but counts how large the file would be (GetSaveSize). The numbers are kept, but not used.
	bool CreateNull(int unused1, int unused2, const Toshi::TCString& fileName);
	void Destroy(); // writes a text file, and closes it

	bool Serialise(); // the whole game
	bool Deserialise();

	bool WriteHeaderBlock();
	bool ReadHeaderBlock();
	bool WriteClassBlock();
	bool ReadClassBlock();

	int GetHeaderPlayerMoney() const;
	int GetHeaderGameYear() const;
	int GetHeaderGameMonth() const;
	float GetHeaderParkRating() const;
	Toshi::TPWString GetHeaderDisplayName() const;
	Toshi::TLString GetHeaderSaveType() const; // the text named like the mission
	bool GetHeaderSaveDate(Toshi::TDateTime& date) const;

	// The version of the class when the file was written; 0 if it didn't exist.
	unsigned int GetClassVersion(const Toshi::TClass& type);
	unsigned short GetClassVersionMajor(const Toshi::TClass& type);
	unsigned short GetClassVersionMinor(const Toshi::TClass& type);
	bool IsClassVersionsAvailable() const;

	bool IsASCII() const;
	SAVEFILE_TYPE GetFileType() const;
	SAVEDATA_ERROR GetLastError();
	int GetSaveSize() const;
	void AddSaveSize(Toshi::TFile* file); // of CreateBinarySubFile

	// Further files next to this one, "<file name>.s00" and so on, for large data.
	Toshi::TFile* CreateBinarySubFile(Toshi::TCString& name);
	Toshi::TFile* OpenBinarySubFile(Toshi::TCString& name); // the name isn't used

	// Text files only; the second variant numbers the sections: "name[index]".
	void StartSubSection(const char* name);
	void StartSubSection(const char* name, unsigned int& index);
	void EndSubSection(const char* name);
	bool IsEndOfSubSection();
	bool IsLabelValid(const char* name); // whether the next value has the name

	// Read the next value. The name isn't checked. False if the file ends or the data make no sense.
	bool GetValue(const char* name, bool& value);
	bool GetValue(const char* name, signed char& value);
	bool GetValue(const char* name, unsigned char& value);
	bool GetValue(const char* name, unsigned short& value);
	bool GetValue(const char* name, int& value);
	bool GetValue(const char* name, unsigned int& value);
	bool GetValue(const char* name, float& value);
	bool GetValue(const char* name, Toshi::TLString& value);
	bool GetValue(const char* name, Toshi::TCString& value);
	bool GetValue(const char* name, Toshi::TPCString& value);
	// Quirk `save-wide-strings`: wide strings of text files come back empty, as the reader takes them for plain ones.
	bool GetValue(const char* name, Toshi::TWString& value);
	bool GetValue(const char* name, Toshi::TPWString& value);
	bool GetValue(const char* name, Toshi::TVector2& value);
	bool GetValue(const char* name, Toshi::TVector3& value);
	bool GetValue(const char* name, Toshi::TQuaternion& value);
	bool GetValue(const char* name, PPropertyValue& value);
	bool GetValue(const char* name, float* values, int count);
	bool GetValue(const char* name, int* values, int count);
	bool GetValue(const char* name, int* values, int maxCount, int& count);
	bool GetValue(const char* name, unsigned int* values, int count);
	bool GetValue(const char* name, bool* values, int count);
	bool GetValue(const char* name, Toshi::TPCString* values, int count);

	// Nothing is written for arrays without elements.
	void PutValue(const char* name, const bool& value);
	void PutValue(const char* name, const signed char& value);
	void PutValue(const char* name, const unsigned char& value);
	void PutValue(const char* name, const unsigned short& value);
	void PutValue(const char* name, const int& value);
	void PutValue(const char* name, const unsigned int& value);
	void PutValue(const char* name, const float& value);
	void PutValue(const char* name, const Toshi::TLString& value);
	void PutValue(const char* name, const Toshi::TCString& value);
	void PutValue(const char* name, const Toshi::TPCString& value);
	void PutValue(const char* name, const Toshi::TWString& value);
	void PutValue(const char* name, const Toshi::TPWString& value);
	void PutValue(const char* name, const Toshi::TVector2& value);
	void PutValue(const char* name, const Toshi::TVector3& value);
	void PutValue(const char* name, const Toshi::TQuaternion& value);
	void PutValue(const char* name, const PPropertyValue& value);
	void PutValue(const char* name, const float* values, int count);
	void PutValue(const char* name, const int* values, int count);
	void PutValue(const char* name, const unsigned int* values, int count);
	void PutValue(const char* name, const bool* values, int count);
	void PutValue(const char* name, const Toshi::TPCString* values, int count);

	static Toshi::TClass m_sClass;

	static const Toshi::TCString sm_szDefaultSavegameDirectory;
	static const Toshi::TCString sm_szDefaultSavegameFileName;
	static const Toshi::TCString sm_szDefaultMissionDirectory;
	static const Toshi::TCString sm_szDefaultMissionFileName;
	static const int sm_ciMaxBinarySubFiles;
	static const int sm_ciMaxStringLength;

private:
	friend struct jpog::SaveDataHelpers;

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	// Makes it "<name><number>", or leaves it for negative numbers.
	void PostFixFileName(Toshi::TCString& fileName, int number);
	Toshi::TCString CreateFullFileName(const Toshi::TCString& directory, const Toshi::TCString& fileName,
	                                   int subFile); // -1: the file itself

	PProperties* CreateSubProperty(PProperties* parent, const char* name);
	PProperties* CreateSubProperty(PProperties* parent, const char* name, unsigned int index);
	PProperties* GetSubProperty(PProperties* parent, const char* name);
	PProperties* GetSubProperty(PProperties* parent, const char* name, unsigned int& index);
	void TestCurValueLabel(const char* name); // only looks in the original
	void TestCurValueLabel(const char* name, unsigned int& index);
	// The value with the name in the current sub-section. Null for binary files.
	const PPropertyValue* GetCurPropertyValue(const char* name);
	bool TransferFile(Toshi::TFile* from, Toshi::TFile* to, int bufferSize, unsigned char* buffer);

	static bool sm_bInitialisedStatics;
	static Toshi::TPCString sm_psHeaderBlockName;
	static Toshi::TPCString sm_psClassBlockName;
	static Toshi::TPCString sm_psDataBlockName;
	static Toshi::TPCString sm_psOurHeader;
	static Toshi::TPCString sm_psOurVersion;
	static Toshi::TPCString sm_psName;
	static Toshi::TPCString sm_psVersion;
	static Toshi::TPCString sm_psPlayerMoney;
	static Toshi::TPCString sm_psGameYear;
	static Toshi::TPCString sm_psGameMonth;
	static Toshi::TPCString sm_psParkRating;
	static Toshi::TPCString sm_psSaveName;
	static Toshi::TPCString sm_psLocalTime1;
	static Toshi::TPCString sm_psLocalTime2;
	static Toshi::TPCString sm_psFreePlay;
	static Toshi::TPCString sm_psNumBinarySubFiles;

	enum Mode : int
	{
		MODE_CLOSED = -1,
		MODE_WRITE,
		MODE_READ
	};

	SAVEFILE_TYPE m_eType;
	Mode m_eMode;
	bool m_bHasClassVersions;
	Toshi::TWString m_oDisplayName;
	Toshi::TCString m_oFileName;
	Toshi::TCString m_oDirectory;
	int m_iUnused1;
	int m_iUnused2;
	int m_iNumSubFiles;
	// Text files. The blocks are deleted by Destroy.
	PPropertyWriter* m_pWriter;
	PPropertyReader* m_pReader;
	PProperties* m_pHeader;
	PProperties* m_pClassVersions;
	PProperties* m_pData;
	Toshi::TNodeList<jpog::SavePosition> m_oPositions;
	PProperties* m_pSubSection;
	Toshi::TQList<PProperties::PProperty>::Iterator m_oNext;
	bool m_bText;
	Toshi::TSortedArray<jpog::SavedClassVersion, jpog::SavedClassNameComparator> m_oClassVersions;
	// Binary files.
	Toshi::TFile* m_pNullFile; // m_pFile if that is one
	Toshi::TFile* m_pFile;
	int m_iHeaderYear;
	int m_iHeaderMonth;
	int m_iHeaderMoney;
	float m_fHeaderRating;
	Toshi::TWString m_oHeaderName;
	Toshi::TPCString m_oHeaderSaveName;
	Toshi::TDateTime m_oHeaderDate;
	int m_iSaveSize;
	int m_iUnknownA4;
	int m_iUnknownA8;
	int m_iUnknownAC;
	bool m_bUnknownB0;
	SAVEDATA_ERROR m_eLastError;
};

JPOG_ASSERT_SIZE(ASaveData, 0xB8);
