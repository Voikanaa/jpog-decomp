#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TObject.h"

class PProperties;

namespace Toshi
{

// A value that changes with the time (TGuiInterface.dll). The virtual order matches the original vtables
// (symbols/vtables.csv).
class TGUIFunction : public TObject
{
public:
	TGUIFunction();
	TGUIFunction(float frequency, float phase, float scale, float offset);
	~TGUIFunction() override;

	TClass& GetClass() const override;
	virtual TGUIFunction* Clone() const = 0;
	virtual bool Deserialise(const PProperties* properties);
	virtual bool Serialise(PProperties* properties);
	// Before the scale and the offset.
	virtual float ComputeNormalised(float time) const = 0;

	float Compute(float time) const;

	TGUI_DATA static TClass m_sClass;

protected:
	TGUIFunction(const TGUIFunction& other);

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	float m_fFrequency = 1.0f;
	float m_fPhase = 0.0f;
	float m_fScale = 1.0f;
	float m_fOffset = 0.0f;
};

JPOG_ASSERT_SIZE(TGUIFunction, 0x14);

class TGUIConstantFunction : public TGUIFunction
{
public:
	TGUIConstantFunction();
	TGUIConstantFunction(float frequency, float phase, float scale, float offset);
	TGUIConstantFunction(const TGUIConstantFunction& other);
	~TGUIConstantFunction() override;

	TClass& GetClass() const override;
	TGUIConstantFunction* Clone() const override;
	float ComputeNormalised(float time) const override; // 0

	TGUI_DATA static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

class TGUISineFunction : public TGUIFunction
{
public:
	TGUISineFunction();
	TGUISineFunction(float frequency, float phase, float scale, float offset);
	TGUISineFunction(const TGUISineFunction& other);
	~TGUISineFunction() override;

	TClass& GetClass() const override;
	TGUISineFunction* Clone() const override;
	float ComputeNormalised(float time) const override;

	TGUI_DATA static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

// Rises from -1 to 1, then starts again.
class TGUISawtoothFunction : public TGUIFunction
{
public:
	TGUISawtoothFunction();
	TGUISawtoothFunction(float frequency, float phase, float scale, float offset);
	TGUISawtoothFunction(const TGUISawtoothFunction& other);
	~TGUISawtoothFunction() override;

	TClass& GetClass() const override;
	TGUISawtoothFunction* Clone() const override;
	float ComputeNormalised(float time) const override;

	TGUI_DATA static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

} // namespace Toshi
