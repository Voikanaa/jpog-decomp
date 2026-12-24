#include "game/AParser.h"

#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TFile;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AParser, TObject)

namespace
{

// The original reads past the end of the file and writes past the end of long tokens. Here the file ends with zeros,
// and tokens that don't fit are errors.
char CharacterAt(const char* buffer, int length, int position)
{
	return position < length ? buffer[position] : '\0';
}

} // namespace

AParser::AParser() : m_pFile(nullptr), m_aBuffer{}, m_szToken{}, m_iBufferLength(0), m_iPosition(0), m_iLine(0)
{
}

// The original leaves the file open.
AParser::~AParser()
{
	CloseFile();
}

bool AParser::OpenFile(const TCString& path)
{
	CloseFile();
	m_iBufferLength = 0;
	m_iPosition = 0;
	m_iLine = 0;
	m_szToken[0] = '\0';
	m_pFile = TFile::Create(path, 1);
	return m_pFile != nullptr;
}

void AParser::CloseFile()
{
	if (m_pFile != nullptr)
	{
		TFile::Destroy(m_pFile);
		m_pFile = nullptr;
	}
}

bool AParser::GetToken(const TCString& token, bool peek)
{
	do
	{
		SkipWhiteSpace();
	} while (SkipComments());

	const int length = token.Length();
	if (m_iBufferLength - m_iPosition < length && !FillBuffer())
		return false;
	const char* text = token.GetString(0);
	bool matches = length < MAX_TOKEN;
	for (int i = 0; i < length && matches; ++i)
		matches = CharacterAt(m_aBuffer, m_iBufferLength, m_iPosition + i) == text[i];
	if (!matches)
	{
		if (!peek)
			m_szToken[0] = '\0';
		return false;
	}
	if (!peek)
	{
		for (int i = 0; i < length; ++i)
			m_szToken[i] = text[i];
		m_szToken[length] = '\0';
		m_iPosition += length;
	}
	return true;
}

bool AParser::GetTokenVarName()
{
	do
	{
		SkipWhiteSpace();
	} while (SkipComments());
	if (!FillBuffer())
		return false;

	int length = 0;
	for (;; ++length)
	{
		const char character = CharacterAt(m_aBuffer, m_iBufferLength, m_iPosition + length);
		if (!IsAlpha(character) && !IsNum(character) && character != '_')
			break;
		if (length == MAX_TOKEN - 1)
			return false;
		m_szToken[length] = character;
	}
	m_szToken[length] = '\0';
	m_iPosition += length;
	return true;
}

bool AParser::GetTokenString()
{
	do
	{
		SkipWhiteSpace();
	} while (SkipComments());
	if (!FillBuffer() || m_aBuffer[m_iPosition] != '"')
		return false;

	const int start = m_iPosition + 1;
	int length = 0;
	for (;; ++length)
	{
		if (start + length >= m_iBufferLength || length == MAX_TOKEN - 1)
			return false;
		const char character = m_aBuffer[start + length];
		if (character == '"')
			break;
		m_szToken[length] = character;
	}
	m_szToken[length] = '\0';
	m_iPosition += length + 2;
	return true;
}

bool AParser::GetTokenNumber(bool& isFloat, int& integer, float& number)
{
	isFloat = false;
	integer = 0;
	number = 0.0f;
	do
	{
		SkipWhiteSpace();
	} while (SkipComments());
	if (!FillBuffer())
		return false;

	int length = 0;
	const bool isNegative = m_aBuffer[m_iPosition] == '-';
	if (isNegative)
	{
		m_szToken[0] = '-';
		length = 1;
	}
	bool hasDigits = false;
	unsigned int value = 0; // unsigned: numbers that are too large wrap around
	unsigned int divisor = 1;
	for (;; ++length)
	{
		const char character = CharacterAt(m_aBuffer, m_iBufferLength, m_iPosition + length);
		if (character == '.')
		{
			if (isFloat)
				return false;
			isFloat = true;
			divisor = 10;
			number = static_cast<float>(static_cast<int>(value));
		}
		else if (IsNum(character))
		{
			const int digit = character - '0';
			if (isFloat)
			{
				number += static_cast<float>(digit) / static_cast<float>(static_cast<int>(divisor));
				divisor *= 10;
			}
			else
				value = value * 10 + static_cast<unsigned int>(digit);
			hasDigits = true;
		}
		else
			break;
	}
	integer = static_cast<int>(value);
	if (!hasDigits)
		return false;
	if (isNegative)
	{
		if (isFloat)
			number = -number;
		else
			integer = static_cast<int>(0 - value);
	}
	m_iPosition += length;
	return true;
}

bool AParser::SkipWhiteSpace()
{
	for (;; ++m_iPosition)
	{
		if (m_iPosition >= m_iBufferLength && !FillBuffer())
			return false;
		const char character = m_aBuffer[m_iPosition];
		if (character == '\n')
			++m_iLine;
		else if (character != ' ' && character != '\t' && character != '\r')
			return true;
	}
}

bool AParser::SkipComments()
{
	if (m_iPosition >= m_iBufferLength && !FillBuffer())
		return false;

	if (m_aBuffer[m_iPosition] == ';')
	{
		while (m_aBuffer[m_iPosition] != '\r' && m_aBuffer[m_iPosition] != '\n')
		{
			++m_iPosition;
			if (m_iPosition >= m_iBufferLength && !FillBuffer())
				return false;
		}
		++m_iLine;
		return true;
	}

	if (m_aBuffer[m_iPosition] != '/' || !FillBuffer() || m_iPosition + 1 >= m_iBufferLength ||
	    m_aBuffer[m_iPosition + 1] != '*')
		return false;
	m_iPosition += 2;
	bool afterStar = false;
	for (;; ++m_iPosition)
	{
		if (m_iPosition >= m_iBufferLength && !FillBuffer())
			return false;
		const char character = m_aBuffer[m_iPosition];
		if (afterStar && character == '/')
		{
			++m_iPosition;
			return true;
		}
		afterStar = character == '*';
		if (character == '\n')
			++m_iLine;
	}
}

bool AParser::FillBuffer()
{
	const int rest = m_iBufferLength - m_iPosition;
	if (rest >= MAX_TOKEN)
		return true;
	if (m_pFile == nullptr) // the original crashes
		return false;
	m_pFile->Seek(-rest, TFile::TSEEK_CUR);
	m_iBufferLength = m_pFile->Read(m_aBuffer, BUFFER_SIZE);
	m_iPosition = 0;
	return m_iBufferLength > 0;
}

bool AParser::IsNum(char character)
{
	return character >= '0' && character <= '9';
}

bool AParser::IsAlpha(char character)
{
	return character >= 'A' && character <= 'z';
}

bool AParser::PeekToken(const TCString& token)
{
	return GetToken(token, true);
}
