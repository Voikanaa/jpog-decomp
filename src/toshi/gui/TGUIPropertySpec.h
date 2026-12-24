#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/strings/TCStringPool.h"

namespace Toshi
{

class TClass;
// MSVC has to know this before the class is defined; see the definition.
#if defined(_MSC_VER)
class __multiple_inheritance TGUIDeserialisable;
#else
class TGUIDeserialisable;
#endif

// Describes a property a GUI object can have in a file: its name and type, and how to read and change it
// (TGuiInterface.dll). The virtual order matches the original vtables (symbols/vtables.csv).
class TGUIPropertySpec
{
public:
	// Orders by name.
	struct Comparator
	{
		static int Compare(const TGUIPropertySpec* a, const TGUIPropertySpec* b)
		{
			return a->m_oName.Compare(b->m_oName);
		}
	};

	explicit TGUIPropertySpec(const TPCString& name);
	virtual ~TGUIPropertySpec();
	TGUIPropertySpec& operator=(const TGUIPropertySpec& other);

	virtual TGUIPropertySpec* Clone() const = 0;
	virtual void set(TGUIDeserialisable* object, const PPropertyValue& value) const = 0;
	virtual PPropertyValue get(const TGUIDeserialisable* object) const = 0;
	virtual bool validate(const TGUIDeserialisable* object, const PPropertyValue& value) const = 0;

	bool operator==(const TGUIPropertySpec& other); // the same name

	const TPCString& GetName() const;
	void SetName(const TPCString& name);
	const TClass* GetType() const;
	void SetType(const TClass* type);
	// Whether an object sets the property itself when it is read from a file.
	bool AllowsAutoInstall() const;
	const TClass* GetSourceClass() const; // the class that has the property
	int GetSortHint() const;
	// A property with one of a set of names; its value is the name's index.
	bool IsEnumerated() const;
	int GetEnumCount() const;
	const TPCString& GetEnumName(int value) const;
	int GetEnumValue(const TPCString& name) const; // -1 if there is none
	// A property with the name of a class.
	bool IsClassName() const;
	const TClass* GetBaseClass() const; // of the classes it can name

protected:
	TGUIPropertySpec(const TPCString& name, const TClass* type, bool autoInstall, const TClass* source, int sortHint);
	TGUIPropertySpec(const TPCString& name, const TClass* type, bool autoInstall, const TClass* source, int sortHint,
	                 const TClass* baseClass);
	TGUIPropertySpec(const TPCString& name, const TClass* type, bool autoInstall, const TClass* source, int sortHint,
	                 int enumCount, const char* const* enumNames);
	TGUIPropertySpec(const TGUIPropertySpec& other);

private:
	enum Kind : int
	{
		KIND_PLAIN,
		KIND_ENUMERATED,
		KIND_CLASS_NAME,
	};

	const TClass* m_pType;
	TPCString m_oName;
	bool m_bAutoInstall = false;
	const TClass* m_pSourceClass = nullptr;
	int m_iSortHint = 0;
	Kind m_eKind = KIND_PLAIN;
	union
	{
		int m_iEnumCount;
		const TClass* m_pBaseClass = nullptr;
	};
	TPCString* m_aEnumNames = nullptr;
	int m_iUnused = 0;
};

JPOG_ASSERT_SIZE(TGUIPropertySpec, 0x28);

// A property that member functions of the object read and change.
class TGUIPropertySpecSimple : public TGUIPropertySpec
{
public:
	using SetFunction = void (TGUIDeserialisable::*)(const PPropertyValue& value);
	using GetFunction = PPropertyValue (TGUIDeserialisable::*)() const;

	explicit TGUIPropertySpecSimple(const TPCString& name); // only to look for the name
	TGUIPropertySpecSimple(const TPCString& name, SetFunction set, GetFunction get, const TClass* type,
	                       bool autoInstall, const TClass* source, int sortHint);
	TGUIPropertySpecSimple(const TPCString& name, SetFunction set, GetFunction get, const TClass* type,
	                       bool autoInstall, const TClass* source, int sortHint, const TClass* baseClass);
	TGUIPropertySpecSimple(const TPCString& name, SetFunction set, GetFunction get, const TClass* type,
	                       bool autoInstall, const TClass* source, int sortHint, int enumCount,
	                       const char* const* enumNames);
	~TGUIPropertySpecSimple() override;
	TGUIPropertySpecSimple& operator=(const TGUIPropertySpecSimple& other);

	TGUIPropertySpecSimple* Clone() const override;
	void set(TGUIDeserialisable* object, const PPropertyValue& value) const override;
	PPropertyValue get(const TGUIDeserialisable* object) const override;
	bool validate(const TGUIDeserialisable* object, const PPropertyValue& value) const override;

private:
	using ValidateFunction = bool (TGUIDeserialisable::*)(const PPropertyValue& value) const;

	TGUIPropertySpecSimple(const TGUIPropertySpecSimple& other);

	SetFunction m_fnSet = nullptr;
	GetFunction m_fnGet = nullptr;
	ValidateFunction m_fnValidate = nullptr; // nothing sets it; the original leaves it undefined
};

JPOG_ASSERT_SIZE(TGUIPropertySpecSimple, 0x40);

} // namespace Toshi
