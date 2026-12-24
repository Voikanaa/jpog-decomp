#pragma once

class PPropertyValue;

// Arrays of PGUIPropertyValueFactory (private to PGUICore.dll).
namespace jpog::pguicore
{

int GetValueCount(const PPropertyValue* values);
PPropertyValue* CopyValues(const PPropertyValue* values);

} // namespace jpog::pguicore
