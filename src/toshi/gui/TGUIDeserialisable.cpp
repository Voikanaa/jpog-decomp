#include "toshi/gui/TGUIDeserialisable.h"

#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyName.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/gui/TGUIStyle.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

namespace Toshi
{

JPOG_DEFINE_ABSTRACT_CLASS(TGUIDeserialisable, TObject)

namespace
{

TPCString GetTypeName()
{
	return TSystem::GetCStringPool()->Get("type");
}

} // namespace

TGUIDeserialisable::TGUIDeserialisable()
{
}

TGUIDeserialisable::TGUIDeserialisable(const TGUIDeserialisable& other) : TObject(other)
{
}

TGUIDeserialisable::~TGUIDeserialisable()
{
}

bool TGUIDeserialisable::Deserialise(const PProperties* properties)
{
	const PropertySet& specs = *GetPropertyInfoSet();
	for (int i = 0; i < specs.GetNumElements(); ++i)
	{
		const TGUIPropertySpec& spec = *specs[i];
		const PPropertyValue* value = spec.AllowsAutoInstall() ? properties->GetProperty(spec.GetName()) : nullptr;
		if (value == nullptr)
			continue;

		const TCString property = TCString("InstallProperties: Property '") + spec.GetName().GetCString();
		if (spec.IsEnumerated())
		{
			if (!value->IsType(PPropertyValue::TYPE_TPCSTRING))
			{
				GetInterface()->Error(property + "' of incorrect type " + PPropertyValue::ToString(spec.GetType()));
				return false;
			}
			const TPCString& name = value->GetTPCString();
			const int number = spec.GetEnumValue(name);
			if (number < 0)
			{
				GetInterface()->Error(property + "' has unknown enumeration value " + name.GetCString());
				return false;
			}
			SetProperty(spec.GetName(), PPropertyValue(number));
		}
		else
		{
			if (!value->CanBeType(spec.GetType()))
			{
				GetInterface()->Error(property + "' of incorrect type; expected " +
				                      PPropertyValue::ToString(spec.GetType()));
				return false;
			}
			SetProperty(spec.GetName(), *value);
		}
	}
	return true;
}

bool TGUIDeserialisable::Serialise(PProperties* properties)
{
	properties->PutProperty(GetTypeName(), PPropertyValue(TSystem::GetCStringPool()->Get(GetClass().GetName())));

	const OrderedPropertySet& specs = *GetPropertyInfoOrderedSet();
	for (int i = 0; i < specs.GetNumElements(); ++i)
	{
		const TGUIPropertySpec& spec = *specs[i];
		if (!spec.AllowsAutoInstall())
			continue;
		const PPropertyValue value = spec.get(this);
		if (spec.IsEnumerated())
			properties->PutProperty(spec.GetName(), PPropertyValue(spec.GetEnumName(value.GetInteger())));
		else if (spec.GetType() == &TGUITextureSection::m_sClass)
		{
			// The original crashes without a section.
			const auto* section = static_cast<const TGUITextureSection*>(value.GetTObject());
			if (section != nullptr)
				properties->PutProperty(spec.GetName(), PPropertyValue(section->GetName()));
		}
		else if (spec.GetType() == &TGUIStyle::m_sClass)
		{
			const auto* style = static_cast<const TGUIStyle*>(value.GetTObject());
			if (style != nullptr)
				properties->PutProperty(spec.GetName(), PPropertyValue(style->GetName()));
		}
		else if (value.IsDefined() && !value.IsEmpty())
			properties->PutProperty(spec.GetName(), value);
	}
	return true;
}

int TGUIDeserialisable::GetPropertyCount() const
{
	return GetPropertyInfoSet()->GetNumElements();
}

const TGUIPropertySpec* TGUIDeserialisable::FindPropertyInfo(const TPCString& name) const
{
	TGUIPropertySpecSimple named(name);
	const OrderedPropertySet& specs = *GetPropertyInfoOrderedSet();
	const int index = specs.Find(&named);
	return index == -1 ? nullptr : specs[index];
}

const TGUIPropertySpec* TGUIDeserialisable::GetPropertyInfo(int index) const
{
	return (*GetPropertyInfoSet())[index];
}

bool TGUIDeserialisable::ValidatePropertyInfo(const TGUIPropertySpec* spec) const
{
	return spec != nullptr && GetClass().IsA(*spec->GetSourceClass());
}

TGUIDeserialisable* TGUIDeserialisable::Create(TGUIInterface* interface_, const PProperties* properties)
{
	const PPropertyValue* type = properties->GetProperty(GetTypeName());
	if (type == nullptr)
	{
		interface_->Error(TCString("Deserialise: Object has no 'type' property specified"));
		return nullptr;
	}
	if (!type->IsType(PPropertyValue::TYPE_TPCSTRING))
	{
		interface_->Error(TCString("Deserialise: Incorrect type for 'type' property"));
		return nullptr;
	}
	const TPCString name = type->GetTPCString();
	const TClass* cls = TClass::Find(name.GetCString().GetString(0), nullptr);
	if (cls == nullptr)
	{
		interface_->Error(TCString("Deserialise: Object has unknown type ") + name.GetCString());
		return nullptr;
	}
	if (!cls->IsA(m_sClass))
	{
		interface_->Error(TCString("Deserialise: Type specified for object is not allowed"));
		return nullptr;
	}
	auto* object = static_cast<TGUIDeserialisable*>(cls->CreateObject());
	if (object == nullptr)
	{
		interface_->Error(TCString("Deserialise: Could not create object"));
		return nullptr;
	}
	object->SetInterface(interface_);
	return object;
}

bool TGUIDeserialisable::SetProperty(const TPCString& name, const PPropertyValue& value)
{
	const TGUIPropertySpec* spec = FindPropertyInfo(name);
	if (spec == nullptr)
		return false;
	spec->set(this, value);
	return true;
}

bool TGUIDeserialisable::SetProperty(const PPropertyName& name, const PPropertyValue& value)
{
	return SetProperty(name.GetName(), value);
}

bool TGUIDeserialisable::SetProperty(const TGUIPropertySpec* spec, const PPropertyValue& value)
{
	if (!ValidatePropertyInfo(spec))
		return false;
	spec->set(this, value);
	return true;
}

PPropertyValue TGUIDeserialisable::GetProperty(const TPCString& name, bool& found) const
{
	const TGUIPropertySpec* spec = FindPropertyInfo(name);
	found = spec != nullptr;
	return found ? spec->get(this) : PPropertyValue();
}

PPropertyValue TGUIDeserialisable::GetProperty(const PPropertyName& name, bool& found) const
{
	return GetProperty(name.GetName(), found);
}

PPropertyValue TGUIDeserialisable::GetProperty(const TGUIPropertySpec* spec, bool& found) const
{
	found = ValidatePropertyInfo(spec);
	return found ? spec->get(this) : PPropertyValue();
}

bool TGUIDeserialisable::ValidateProperty(const TPCString& name, const PPropertyValue& value) const
{
	const TGUIPropertySpec* spec = FindPropertyInfo(name);
	return spec != nullptr && spec->validate(this, value);
}

bool TGUIDeserialisable::ValidateProperty(const PPropertyName& name, const PPropertyValue& value) const
{
	return ValidateProperty(name.GetName(), value);
}

const PPropertyValue* TGUIDeserialisable::GetRequiredProperty(const PProperties* properties, const TPCString& name,
                                                              const TClass* type)
{
	return GetRequiredProperty(properties, PPropertyName(name), type);
}

const PPropertyValue* TGUIDeserialisable::GetRequiredProperty(const PProperties* properties, const TPCString& name,
                                                              const TPCString& subName, const TClass* type)
{
	return GetRequiredProperty(properties, PPropertyName(name, subName), type);
}

const PPropertyValue* TGUIDeserialisable::GetRequiredProperty(const PProperties* properties, const PPropertyName& name,
                                                              const TClass* type)
{
	if (properties->GetProperty(name) != nullptr)
		return GetOptionalProperty(properties, name, type);
	GetInterface()->Error(TCString(GetClass().GetName()), TCString("Required property '") + name + "' not specified");
	return nullptr;
}

const PPropertyValue* TGUIDeserialisable::GetOptionalProperty(const PProperties* properties, const TPCString& name,
                                                              const TClass* type)
{
	return GetOptionalProperty(properties, PPropertyName(name), type);
}

const PPropertyValue* TGUIDeserialisable::GetOptionalProperty(const PProperties* properties, const TPCString& name,
                                                              const TPCString& subName, const TClass* type)
{
	return GetOptionalProperty(properties, PPropertyName(name, subName), type);
}

const PPropertyValue* TGUIDeserialisable::GetOptionalProperty(const PProperties* properties, const PPropertyName& name,
                                                              const TClass* type)
{
	const PPropertyValue* value = properties->GetProperty(name);
	if (value == nullptr || value->CanBeType(type))
		return value;
	GetInterface()->Error(TCString(GetClass().GetName()), TCString("Incorrect type of '") + name + "' property");
	return nullptr;
}

} // namespace Toshi
