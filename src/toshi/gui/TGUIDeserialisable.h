#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/gui/TGUIPropertySpec.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TArray.h"
#include "toshi/kernel/containers/TSortedArray.h"

class PProperties;
class PPropertyName;

namespace Toshi
{

class TGUIInterface;

// Empty. MSVC makes pointers to member functions larger for classes with two base classes, and the original's
// pointers to those of TGUIDeserialisable (in TGUIPropertySpecSimple) are.
class TGUISecondBase
{
};

// Anything in a GUI file that is made from a set of properties (TGuiInterface.dll). The virtual order matches the
// original vtables (symbols/vtables.csv).
class TGUIDeserialisable : public TObject, private TGUISecondBase
{
public:
	using PropertySet = TArray<TGUIPropertySpec*>;
	using OrderedPropertySet = TSortedArray<TGUIPropertySpec*, TGUIPropertySpec::Comparator>;

	TGUIDeserialisable();
	TGUIDeserialisable(const TGUIDeserialisable& other);
	~TGUIDeserialisable() override;
	TGUIDeserialisable& operator=(const TGUIDeserialisable&) = delete;

	TClass& GetClass() const override;
	// Sets the object's properties from `properties`. False, and a call of TGUIInterface::Error, if one is wrong.
	virtual bool Deserialise(const PProperties* properties);
	virtual bool Serialise(PProperties* properties);
	virtual int GetPropertyCount() const;
	// Null if there is none.
	virtual const TGUIPropertySpec* FindPropertyInfo(const TPCString& name) const;
	virtual const TGUIPropertySpec* GetPropertyInfo(int index) const;
	// Whether the object has the property.
	virtual bool ValidatePropertyInfo(const TGUIPropertySpec* spec) const;
	virtual void SetInterface(TGUIInterface* interface_) = 0;
	virtual TGUIInterface* GetInterface() const = 0;

protected:
	virtual const TArray<TGUIPropertySpec*>* GetPropertyInfoSet() const = 0;
	virtual const TSortedArray<TGUIPropertySpec*, TGUIPropertySpec::Comparator>* GetPropertyInfoOrderedSet() const = 0;

public:
	// An object of the class the property "type" names, or null after an error. Its other properties aren't set.
	static TGUIDeserialisable* TSTDCALL Create(TGUIInterface* interface_, const PProperties* properties);

	// False if the object doesn't have the property.
	bool SetProperty(const TPCString& name, const PPropertyValue& value);
	bool SetProperty(const PPropertyName& name, const PPropertyValue& value);
	bool SetProperty(const TGUIPropertySpec* spec, const PPropertyValue& value);
	PPropertyValue GetProperty(const TPCString& name, bool& found) const;
	PPropertyValue GetProperty(const PPropertyName& name, bool& found) const;
	PPropertyValue GetProperty(const TGUIPropertySpec* spec, bool& found) const;
	bool ValidateProperty(const TPCString& name, const PPropertyValue& value) const;
	bool ValidateProperty(const PPropertyName& name, const PPropertyValue& value) const;

	TGUI_DATA static TClass m_sClass;

protected:
	// Null after an error if the property isn't there (unless it's optional) or can't be `type`.
	const PPropertyValue* GetRequiredProperty(const PProperties* properties, const TPCString& name, const TClass* type);
	const PPropertyValue* GetRequiredProperty(const PProperties* properties, const TPCString& name,
	                                          const TPCString& subName, const TClass* type);
	const PPropertyValue* GetRequiredProperty(const PProperties* properties, const PPropertyName& name,
	                                          const TClass* type);
	const PPropertyValue* GetOptionalProperty(const PProperties* properties, const TPCString& name, const TClass* type);
	const PPropertyValue* GetOptionalProperty(const PProperties* properties, const TPCString& name,
	                                          const TPCString& subName, const TClass* type);
	const PPropertyValue* GetOptionalProperty(const PProperties* properties, const PPropertyName& name,
	                                          const TClass* type);

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(TGUIDeserialisable, 4);

} // namespace Toshi
