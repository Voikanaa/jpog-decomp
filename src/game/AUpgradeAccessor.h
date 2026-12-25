#pragma once

#include "game/AAccessor.h"

// An upgrade by its name in the research (SimJP.exe): whether it is finished, and what a component does with it.
class AUpgradeAccessor : public AAccessor
{
public:
	AUpgradeAccessor(const char* name, SetMethod set);
	~AUpgradeAccessor() override;

	bool CallAccessGet(Toshi::TObject* object, PPropertyValue& value) override;
	ABaseAccessor* Clone() override;
};
