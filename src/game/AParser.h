#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TObject.h"

namespace Toshi
{
class TCString;
class TFile;
} // namespace Toshi

// Reads a text file token by token (SimJP.exe). Comments go from `;` to the end of the line or between `/*` and `*/`.
class AParser : public Toshi::TObject
{
public:
	AParser();
	AParser(const AParser&) = delete;
	AParser& operator=(const AParser&) = delete;
	~AParser() override;

	Toshi::TClass& GetClass() const override;

	bool OpenFile(const Toshi::TCString& path);
	void CloseFile();

	static Toshi::TClass m_sClass;

protected:
	// Each skips white space and comments first and puts what it has read in m_szToken. They return false if something
	// else follows.
	bool GetToken(const Toshi::TCString& token, bool peek);          // exactly this text; `peek` stays before it
	bool GetTokenVarName();                                          // letters, digits and [ \ ] ^ _ `; can be empty
	bool GetTokenString();                                           // in double quotes
	bool GetTokenNumber(bool& isFloat, int& integer, float& number); // `number` is only set if there is a point

	bool SkipWhiteSpace(); // false at the end of the file
	bool SkipComments();   // one; false if there is none
	// Makes sure that 0x100 characters are in the buffer, or all the file still has. False at its end.
	bool FillBuffer();
	bool IsNum(char character);
	bool IsAlpha(char character);
	bool PeekToken(const Toshi::TCString& token);

	// Our names.
	static constexpr int BUFFER_SIZE = 0x2000;
	static constexpr int MAX_TOKEN = 0x100;

	Toshi::TFile* m_pFile;
	char m_aBuffer[BUFFER_SIZE];
	char m_szToken[MAX_TOKEN];
	int m_iBufferLength;
	int m_iPosition; // in the buffer
	int m_iLine;     // too high: lines with a comment count more than once

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(AParser, 0x2114);
