#pragma once

#include "toshi/kernel/TObject.h"

class ASaveData;
class AUnit;
struct AUnitIconNode;

// Draws the icons over the units (SimJP.exe). Not written yet: only what finished code uses.
class AUnitIcons : public Toshi::TObject
{
public:
	AUnitIcons();
	AUnitIcons(const AUnitIcons&) = delete;
	AUnitIcons& operator=(const AUnitIcons&) = delete;
	~AUnitIcons() override;
	Toshi::TClass& GetClass() const override;

	virtual bool Serialise(ASaveData& data);
	virtual bool Deserialise(ASaveData& data);
	bool Create();

	// For the unit with this id.
	bool AddIcon(unsigned int unit, bool showsInfo);
	void RemoveIcon(unsigned int unit);
	bool UpdateIcon(AUnit* unit, bool isShown);
	bool SetIconShowInfoMode(AUnitIconNode& icon, bool showsInfo);

	static Toshi::TClass m_sClass;
};
