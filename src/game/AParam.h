#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/strings/TCStringPool.h"

namespace Toshi
{
class TCString;
class TVector2;
class TVector3;
class TVector4;
class TWString;
} // namespace Toshi

class AParams;
class ASaveData;
class PPropertyValue;

enum AParamType : int // our names
{
	PARAM_NONE,
	PARAM_BOOL,
	PARAM_INT,
	PARAM_FLOAT,
	PARAM_VECTOR2,
	PARAM_VECTOR3,
	PARAM_VECTOR4,
	PARAM_CSTRING,
	PARAM_WSTRING,
	PARAM_POOLED_CSTRING,
	PARAM_LSTRING,
	PARAM_POINTER,
	PARAM_PARAMS
};

// A value of any of these types (SimJP.exe): an argument or a result of the functions that the units' scripts call.
// Vectors, strings and lists are copies.
class AParam
{
public:
	AParam();
	explicit AParam(AParamType type); // of this type, with the value that Deserialise begins with
	AParam(const AParam& other);
	AParam(const bool& value);
	AParam(const int& value);
	AParam(const float& value);
	AParam(const Toshi::TVector2& value);
	AParam(const Toshi::TVector3& value);
	AParam(const Toshi::TVector4& value);
	AParam(const char* value);
	AParam(const Toshi::TCString& value);
	AParam(const unsigned short* value);
	AParam(const Toshi::TWString& value);
	AParam(const Toshi::TPCString& value);
	AParam(const Toshi::TLString& value);
	AParam(const void* value);
	AParam(const AParams& value);
	explicit AParam(const PPropertyValue& value);
	~AParam();

	AParam& operator=(const AParam& other);
	AParam& operator=(const bool& value);
	AParam& operator=(const int& value);
	AParam& operator=(const float& value);
	AParam& operator=(const Toshi::TVector2& value);
	AParam& operator=(const Toshi::TVector3& value);
	AParam& operator=(const Toshi::TVector4& value);
	AParam& operator=(const char* value);
	AParam& operator=(const Toshi::TCString& value);
	AParam& operator=(const unsigned short* value);
	AParam& operator=(const Toshi::TWString& value);
	AParam& operator=(const Toshi::TPCString& value);
	AParam& operator=(const Toshi::TLString& value);
	AParam& operator=(const void* value);
	AParam& operator=(const AParams& value);
	AParam& operator=(const PPropertyValue& value); // PARAM_NONE if it is neither a number, a bool nor a string

	// Quirk `param-clear`: a value of 0, false or null keeps its type.
	void Clear();

	// Quirk `param-compare`: all of them, operator!= too, are false for different types and for vectors, unpooled
	// strings and lists; pointers can only be equal or not.
	bool operator==(const AParam& other);
	bool operator!=(const AParam& other);
	bool operator<(const AParam& other);
	bool operator<=(const AParam& other);
	bool operator>(const AParam& other);
	bool operator>=(const AParam& other);

	AParamType GetType() const;
	// Only valid for a value of the type, except that numbers are converted.
	bool GetBool() const;
	int GetInt32() const;
	float GetFloat() const;
	const Toshi::TVector2& GetVector2() const;
	const Toshi::TVector3& GetVector3() const;
	const Toshi::TVector4& GetVector4() const;
	const Toshi::TCString& GetString() const;
	const Toshi::TWString& GetWString() const;
	const Toshi::TWString& GetTString() const;
	const Toshi::TPCString& GetTPCString() const;
	const Toshi::TLString& GetTLString() const;
	const void* GetVoidPtr() const;
	const AParams& GetParams() const;

	// Pointers aren't saved.
	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data);

private:
	void MakeValue(AParamType type); // sets only the value

	AParamType m_eType;
	union
	{
		void* m_pAny; // the whole union
		bool m_bValue;
		int m_iValue;
		float m_fValue;
		Toshi::TVector2* m_pVector2;
		Toshi::TVector3* m_pVector3;
		Toshi::TVector4* m_pVector4;
		Toshi::TCString* m_pCString;
		Toshi::TWString* m_pWString;
		Toshi::TPCString m_oPooledCString;
		Toshi::TLString m_oLString;
		const void* m_pPointer;
		AParams* m_pParams;
	};
};

JPOG_ASSERT_SIZE(AParam, 8);

// A list of values.
class AParams : public Toshi::TObject
{
public:
	AParams();
	explicit AParams(int count);
	AParams(const AParams& other);
	AParams& operator=(const AParams& other);
	~AParams() override;

	Toshi::TClass& GetClass() const override;

	int NumParams() const;
	void SetNumParams(int count); // removes all values if the number changes
	const AParam& GetParam(int index) const;
	AParam& Param(int index);
	void SetParam(int index, const AParam& value);
	void Clear();

	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data);

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	int m_iNumParams;
	AParam* m_pParams;
};

JPOG_ASSERT_SIZE(AParams, 12);
