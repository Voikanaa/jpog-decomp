#include "game/AParam.h"

#include "game/ASaveData.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/math/TVector4.h"
#include "toshi/kernel/strings/TWString.h"
#include "toshi/render/DefineClass.h"

#include <cstddef>
#include <new>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TLString;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TVector2;
using Toshi::TVector3;
using Toshi::TVector4;
using Toshi::TWString;

JPOG_DEFINE_CLASS(AParams, TObject)

AParam::AParam() : m_eType(PARAM_NONE), m_pAny(nullptr)
{
}

AParam::AParam(AParamType type) : m_eType(type), m_pAny(nullptr)
{
	MakeValue(type);
}

AParam::~AParam()
{
	Clear();
}

void AParam::Clear()
{
	if (m_pAny == nullptr)
		return;
	switch (m_eType)
	{
	case PARAM_VECTOR2:
		delete m_pVector2;
		break;
	case PARAM_VECTOR3:
		delete m_pVector3;
		break;
	case PARAM_VECTOR4:
		delete m_pVector4;
		break;
	case PARAM_CSTRING:
		delete m_pCString;
		break;
	case PARAM_WSTRING:
		delete m_pWString;
		break;
	case PARAM_POOLED_CSTRING:
		m_oPooledCString.~TPCString();
		break;
	case PARAM_LSTRING:
		m_oLString.~TLString();
		break;
	case PARAM_PARAMS:
		delete m_pParams;
		break;
	default:
		break;
	}
	m_pAny = nullptr;
	m_eType = PARAM_NONE;
}

AParam& AParam::operator=(const AParam& other)
{
	if (this == &other) // the original would copy what it has just deleted
		return *this;
	switch (other.m_eType)
	{
	case PARAM_BOOL:
		return *this = other.m_bValue;
	case PARAM_INT:
		return *this = other.m_iValue;
	case PARAM_FLOAT:
		return *this = other.m_fValue;
	case PARAM_VECTOR2:
		return *this = *other.m_pVector2;
	case PARAM_VECTOR3:
		return *this = *other.m_pVector3;
	case PARAM_VECTOR4:
		return *this = *other.m_pVector4;
	case PARAM_CSTRING:
		return *this = *other.m_pCString;
	case PARAM_WSTRING:
		return *this = *other.m_pWString;
	case PARAM_POOLED_CSTRING:
		return *this = other.m_oPooledCString;
	case PARAM_LSTRING:
		return *this = other.m_oLString;
	case PARAM_POINTER:
		return *this = other.m_pPointer;
	case PARAM_PARAMS:
		return *this = *other.m_pParams;
	default:
		Clear();
		m_eType = PARAM_NONE;
		return *this;
	}
}

// These copy the value first, as it may belong to this parameter; the original deletes that one before.

AParam& AParam::operator=(const bool& value)
{
	const bool copy = value;
	Clear();
	m_bValue = copy;
	m_eType = PARAM_BOOL;
	return *this;
}

AParam& AParam::operator=(const int& value)
{
	const int copy = value;
	Clear();
	m_iValue = copy;
	m_eType = PARAM_INT;
	return *this;
}

AParam& AParam::operator=(const float& value)
{
	const float copy = value;
	Clear();
	m_fValue = copy;
	m_eType = PARAM_FLOAT;
	return *this;
}

AParam& AParam::operator=(const void* value)
{
	const void* copy = value;
	Clear();
	m_pPointer = copy;
	m_eType = PARAM_POINTER;
	return *this;
}

AParam& AParam::operator=(const TVector2& value)
{
	auto* copy = new TVector2(value);
	Clear();
	m_pVector2 = copy;
	m_eType = PARAM_VECTOR2;
	return *this;
}

AParam& AParam::operator=(const TVector3& value)
{
	auto* copy = new TVector3(value);
	Clear();
	m_pVector3 = copy;
	m_eType = PARAM_VECTOR3;
	return *this;
}

AParam& AParam::operator=(const TVector4& value)
{
	auto* copy = new TVector4(value);
	Clear();
	m_pVector4 = copy;
	m_eType = PARAM_VECTOR4;
	return *this;
}

AParam& AParam::operator=(const TCString& value)
{
	auto* copy = new TCString(value);
	Clear();
	m_pCString = copy;
	m_eType = PARAM_CSTRING;
	return *this;
}

AParam& AParam::operator=(const char* value)
{
	auto* copy = new TCString(value);
	Clear();
	m_pCString = copy;
	m_eType = PARAM_CSTRING;
	return *this;
}

AParam& AParam::operator=(const TWString& value)
{
	auto* copy = new TWString(value);
	Clear();
	m_pWString = copy;
	m_eType = PARAM_WSTRING;
	return *this;
}

AParam& AParam::operator=(const unsigned short* value)
{
	auto* copy = new TWString(value);
	Clear();
	m_pWString = copy;
	m_eType = PARAM_WSTRING;
	return *this;
}

AParam& AParam::operator=(const TPCString& value)
{
	const TPCString copy(value);
	Clear();
	new (&m_oPooledCString) TPCString(copy);
	m_eType = PARAM_POOLED_CSTRING;
	return *this;
}

AParam& AParam::operator=(const TLString& value)
{
	const TLString copy(value);
	Clear();
	new (&m_oLString) TLString(copy);
	m_eType = PARAM_LSTRING;
	return *this;
}

AParam& AParam::operator=(const AParams& value)
{
	auto* copy = new AParams(value);
	Clear();
	m_pParams = copy;
	m_eType = PARAM_PARAMS;
	return *this;
}

AParam& AParam::operator=(const PPropertyValue& value)
{
	const TClass* type = value.GetType();
	if (type == PPropertyValue::TYPE_INT)
		return *this = value.GetInteger();
	if (type == PPropertyValue::TYPE_FLOAT)
		return *this = value.GetFloat();
	if (type == PPropertyValue::TYPE_BOOL)
		return *this = value.GetBoolean();
	if (type == PPropertyValue::TYPE_TPCSTRING)
		return *this = value.GetTPCString();
	if (type == PPropertyValue::TYPE_TLSTRING)
		return *this = value.GetTLString();
	Clear();
	m_eType = PARAM_NONE;
	return *this;
}

AParam::AParam(const AParam& other) : m_eType(PARAM_NONE), m_pAny(nullptr)
{
	*this = other;
}

AParam::AParam(const bool& value) : m_eType(PARAM_NONE), m_pAny(nullptr)
{
	*this = value;
}

AParam::AParam(const int& value) : m_eType(PARAM_NONE), m_pAny(nullptr)
{
	*this = value;
}

AParam::AParam(const float& value) : m_eType(PARAM_NONE), m_pAny(nullptr)
{
	*this = value;
}

AParam::AParam(const TVector2& value) : m_eType(PARAM_NONE), m_pAny(nullptr)
{
	*this = value;
}

AParam::AParam(const TVector3& value) : m_eType(PARAM_NONE), m_pAny(nullptr)
{
	*this = value;
}

AParam::AParam(const TVector4& value) : m_eType(PARAM_NONE), m_pAny(nullptr)
{
	*this = value;
}

AParam::AParam(const TCString& value) : m_eType(PARAM_NONE), m_pAny(nullptr)
{
	*this = value;
}

AParam::AParam(const char* value) : m_eType(PARAM_NONE), m_pAny(nullptr)
{
	*this = value;
}

AParam::AParam(const TWString& value) : m_eType(PARAM_NONE), m_pAny(nullptr)
{
	*this = value;
}

AParam::AParam(const unsigned short* value) : m_eType(PARAM_NONE), m_pAny(nullptr)
{
	*this = value;
}

AParam::AParam(const TPCString& value) : m_eType(PARAM_NONE), m_pAny(nullptr)
{
	*this = value;
}

// The original gives it the type of pooled strings, which would release it as one.
AParam::AParam(const TLString& value) : m_eType(PARAM_NONE), m_pAny(nullptr)
{
	*this = value;
}

AParam::AParam(const AParams& value) : m_eType(PARAM_NONE), m_pAny(nullptr)
{
	*this = value;
}

AParam::AParam(const void* value) : m_eType(PARAM_NONE), m_pAny(nullptr)
{
	*this = value;
}

AParam::AParam(const PPropertyValue& value) : m_eType(PARAM_NONE), m_pAny(nullptr)
{
	*this = value;
}

bool AParam::operator==(const AParam& other)
{
	if (m_eType != other.m_eType)
		return false;
	switch (m_eType)
	{
	case PARAM_BOOL:
		return m_bValue == other.m_bValue;
	case PARAM_INT:
		return m_iValue == other.m_iValue;
	case PARAM_FLOAT:
		return m_fValue == other.m_fValue;
	case PARAM_POOLED_CSTRING:
		return m_oPooledCString == other.m_oPooledCString;
	case PARAM_LSTRING:
		return m_oLString == other.m_oLString;
	case PARAM_POINTER:
		return m_pPointer == other.m_pPointer;
	default:
		return false;
	}
}

bool AParam::operator!=(const AParam& other)
{
	if (m_eType != other.m_eType)
		return false;
	switch (m_eType)
	{
	case PARAM_BOOL:
		return m_bValue != other.m_bValue;
	case PARAM_INT:
		return m_iValue != other.m_iValue;
	case PARAM_FLOAT:
		return m_fValue != other.m_fValue;
	case PARAM_POOLED_CSTRING:
		return m_oPooledCString != other.m_oPooledCString;
	case PARAM_LSTRING:
		return m_oLString != other.m_oLString;
	case PARAM_POINTER:
		return m_pPointer != other.m_pPointer;
	default:
		return false;
	}
}

bool AParam::operator<(const AParam& other)
{
	if (m_eType != other.m_eType)
		return false;
	switch (m_eType)
	{
	case PARAM_BOOL:
		return m_bValue < other.m_bValue;
	case PARAM_INT:
		return m_iValue < other.m_iValue;
	case PARAM_FLOAT:
		return m_fValue < other.m_fValue;
	case PARAM_POOLED_CSTRING:
		return m_oPooledCString.Compare(other.m_oPooledCString) < 0;
	case PARAM_LSTRING:
		return m_oLString.Compare(other.m_oLString) < 0;
	default:
		return false;
	}
}

bool AParam::operator<=(const AParam& other)
{
	if (m_eType != other.m_eType)
		return false;
	switch (m_eType)
	{
	case PARAM_BOOL:
		return m_bValue <= other.m_bValue;
	case PARAM_INT:
		return m_iValue <= other.m_iValue;
	case PARAM_FLOAT:
		return m_fValue <= other.m_fValue;
	case PARAM_POOLED_CSTRING:
		return m_oPooledCString.Compare(other.m_oPooledCString) <= 0;
	case PARAM_LSTRING:
		return m_oLString.Compare(other.m_oLString) <= 0;
	default:
		return false;
	}
}

bool AParam::operator>(const AParam& other)
{
	if (m_eType != other.m_eType)
		return false;
	switch (m_eType)
	{
	case PARAM_BOOL:
		return m_bValue > other.m_bValue;
	case PARAM_INT:
		return m_iValue > other.m_iValue;
	case PARAM_FLOAT:
		return m_fValue > other.m_fValue;
	case PARAM_POOLED_CSTRING:
		return m_oPooledCString.Compare(other.m_oPooledCString) > 0;
	case PARAM_LSTRING:
		return m_oLString.Compare(other.m_oLString) > 0;
	default:
		return false;
	}
}

bool AParam::operator>=(const AParam& other)
{
	if (m_eType != other.m_eType)
		return false;
	switch (m_eType)
	{
	case PARAM_BOOL:
		return m_bValue >= other.m_bValue;
	case PARAM_INT:
		return m_iValue >= other.m_iValue;
	case PARAM_FLOAT:
		return m_fValue >= other.m_fValue;
	case PARAM_POOLED_CSTRING:
		return m_oPooledCString.Compare(other.m_oPooledCString) >= 0;
	case PARAM_LSTRING:
		return m_oLString.Compare(other.m_oLString) >= 0;
	default:
		return false;
	}
}

AParamType AParam::GetType() const
{
	return m_eType;
}

bool AParam::GetBool() const
{
	return m_bValue;
}

int AParam::GetInt32() const
{
	return m_eType == PARAM_FLOAT ? static_cast<int>(m_fValue) : m_iValue;
}

float AParam::GetFloat() const
{
	return m_eType == PARAM_INT ? static_cast<float>(m_iValue) : m_fValue;
}

const TVector2& AParam::GetVector2() const
{
	return *m_pVector2;
}

const TVector3& AParam::GetVector3() const
{
	return *m_pVector3;
}

const TVector4& AParam::GetVector4() const
{
	return *m_pVector4;
}

const TCString& AParam::GetString() const
{
	return *m_pCString;
}

const TWString& AParam::GetWString() const
{
	return *m_pWString;
}

const TWString& AParam::GetTString() const
{
	return *m_pWString;
}

const TPCString& AParam::GetTPCString() const
{
	return m_oPooledCString;
}

const TLString& AParam::GetTLString() const
{
	return m_oLString;
}

const void* AParam::GetVoidPtr() const
{
	return m_pPointer;
}

const AParams& AParam::GetParams() const
{
	return *m_pParams;
}

bool AParam::Serialise(ASaveData& data)
{
	data.PutValue("ParamType", static_cast<int>(m_eType));
	switch (m_eType)
	{
	case PARAM_BOOL:
		data.PutValue("ParamValue", m_bValue);
		break;
	case PARAM_INT:
		data.PutValue("ParamValue", m_iValue);
		break;
	case PARAM_FLOAT:
		data.PutValue("ParamValue", m_fValue);
		break;
	case PARAM_VECTOR2:
		data.PutValue("ParamValue", *m_pVector2);
		break;
	case PARAM_VECTOR3:
		data.PutValue("ParamValue", *m_pVector3);
		break;
	case PARAM_VECTOR4:
		data.PutValue("ParamValue", &m_pVector4->x, 4);
		break;
	case PARAM_CSTRING:
		data.PutValue("ParamValue", *m_pCString);
		break;
	case PARAM_WSTRING:
		data.PutValue("ParamValue", *m_pWString);
		break;
	case PARAM_POOLED_CSTRING:
		data.PutValue("ParamValue", m_oPooledCString);
		break;
	case PARAM_LSTRING:
		data.PutValue("ParamValue", m_oLString);
		break;
	case PARAM_PARAMS:
		m_pParams->Serialise(data);
		break;
	default:
		break;
	}
	return true;
}

bool AParam::Deserialise(ASaveData& data)
{
	Clear();
	int type = PARAM_NONE;
	data.GetValue("ParamType", type);
	if (type < PARAM_NONE || type > PARAM_PARAMS) // not checked in the original
		type = PARAM_NONE;
	m_eType = static_cast<AParamType>(type);
	MakeValue(m_eType);
	switch (m_eType)
	{
	case PARAM_BOOL:
		data.GetValue("ParamValue", m_bValue);
		break;
	case PARAM_INT:
		data.GetValue("ParamValue", m_iValue);
		break;
	case PARAM_FLOAT:
		data.GetValue("ParamValue", m_fValue);
		break;
	case PARAM_VECTOR2:
		data.GetValue("ParamValue", *m_pVector2);
		break;
	case PARAM_VECTOR3:
		data.GetValue("ParamValue", *m_pVector3);
		break;
	case PARAM_VECTOR4:
		data.GetValue("ParamValue", &m_pVector4->x, 4);
		break;
	case PARAM_CSTRING:
		data.GetValue("ParamValue", *m_pCString);
		break;
	case PARAM_WSTRING:
		data.GetValue("ParamValue", *m_pWString);
		break;
	case PARAM_POOLED_CSTRING:
		data.GetValue("ParamValue", m_oPooledCString);
		break;
	case PARAM_LSTRING:
		data.GetValue("ParamValue", m_oLString);
		break;
	case PARAM_PARAMS:
		m_pParams->Deserialise(data);
		break;
	default:
		break;
	}
	return true;
}

void AParam::MakeValue(AParamType type)
{
	m_pAny = nullptr;
	switch (type)
	{
	case PARAM_BOOL:
		m_bValue = true;
		break;
	case PARAM_VECTOR2:
		m_pVector2 = new TVector2(0.0f, 0.0f);
		break;
	case PARAM_VECTOR3:
		m_pVector3 = new TVector3(0.0f, 0.0f, 0.0f);
		break;
	case PARAM_VECTOR4:
		m_pVector4 = new TVector4(0.0f, 0.0f, 0.0f, 0.0f);
		break;
	case PARAM_CSTRING:
		m_pCString = new TCString();
		break;
	case PARAM_WSTRING:
		m_pWString = new TWString();
		break;
	case PARAM_PARAMS:
		m_pParams = new AParams();
		break;
	default: // zero
		break;
	}
}

AParams::AParams() : m_iNumParams(0), m_pParams(nullptr)
{
}

AParams::AParams(int count) : m_iNumParams(0), m_pParams(nullptr)
{
	SetNumParams(count);
}

AParams::AParams(const AParams& other) : TObject(), m_iNumParams(0), m_pParams(nullptr)
{
	*this = other;
}

AParams& AParams::operator=(const AParams& other)
{
	SetNumParams(other.m_iNumParams);
	for (int i = 0; i < m_iNumParams; ++i)
		m_pParams[i] = other.m_pParams[i];
	return *this;
}

AParams::~AParams()
{
	delete[] m_pParams;
}

int AParams::NumParams() const
{
	return m_iNumParams;
}

void AParams::SetNumParams(int count)
{
	if (m_iNumParams == count)
		return;
	delete[] m_pParams;
	m_pParams = count > 0 ? new AParam[static_cast<std::size_t>(count)] : nullptr;
	m_iNumParams = count;
}

const AParam& AParams::GetParam(int index) const
{
	return m_pParams[index];
}

AParam& AParams::Param(int index)
{
	return m_pParams[index];
}

void AParams::SetParam(int index, const AParam& value)
{
	m_pParams[index] = value;
}

void AParams::Clear()
{
	SetNumParams(0);
}

bool AParams::Serialise(ASaveData& data)
{
	data.PutValue("NumParams", m_iNumParams);
	for (int i = 0; i < m_iNumParams; ++i)
		m_pParams[i].Serialise(data);
	return true;
}

bool AParams::Deserialise(ASaveData& data)
{
	int count = 0;
	data.GetValue("NumParams", count);
	SetNumParams(0); // the original keeps a pointer to the deleted values if there are none now
	SetNumParams(count);
	for (int i = 0; i < m_iNumParams; ++i)
		m_pParams[i].Deserialise(data);
	return true;
}
