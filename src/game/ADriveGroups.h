#pragma once

#include "game/ADrive.h"

// Which drives dinosaurs and people have, and which of them win (SimJP.exe).

class ABiologicalDriveGroup : public ADriveGroup
{
	JPOG_DECLARE_DRIVE_CLASS(ABiologicalDriveGroup)

public:
	bool Create(const AActiveUnit& unit) override;
	ADriveValue CalcDriveGroup() override;
};

class ACommandDriveGroup : public ADriveGroup
{
	JPOG_DECLARE_DRIVE_CLASS(ACommandDriveGroup)

public:
	bool Create(const AActiveUnit& unit) override;
	ADriveValue CalcDriveGroup() override;
};

class ADirectiveDriveGroup : public ADriveGroup
{
	JPOG_DECLARE_DRIVE_CLASS(ADirectiveDriveGroup)

public:
	bool Create(const AActiveUnit& unit) override;
	ADriveValue CalcDriveGroup() override;
};

class AHumanBioDriveGroup : public ADriveGroup
{
	JPOG_DECLARE_DRIVE_CLASS(AHumanBioDriveGroup)

public:
	bool Create(const AActiveUnit& unit) override;
	ADriveValue CalcDriveGroup() override;
};

class AHumanPsychDriveGroup : public ADriveGroup
{
	JPOG_DECLARE_DRIVE_CLASS(AHumanPsychDriveGroup)

public:
	bool Create(const AActiveUnit& unit) override;
	ADriveValue CalcDriveGroup() override;
};

class APsychologicalDriveGroup : public ADriveGroup
{
	JPOG_DECLARE_DRIVE_CLASS(APsychologicalDriveGroup)

public:
	bool Create(const AActiveUnit& unit) override;
	bool Deserialise(ASaveData& data) override;
	ADriveValue CalcDriveGroup() override;
};

class ASelfPreservationDriveGroup : public ADriveGroup
{
	JPOG_DECLARE_DRIVE_CLASS(ASelfPreservationDriveGroup)

public:
	bool Create(const AActiveUnit& unit) override;
	ADriveValue CalcDriveGroup() override;
};

class ADinosaurDriveSystem : public ADriveSystem
{
	JPOG_DECLARE_DRIVE_CLASS(ADinosaurDriveSystem)

public:
	bool Create(const AActiveUnit& unit) override;
};

class AHumanDriveSystem : public ADriveSystem
{
	JPOG_DECLARE_DRIVE_CLASS(AHumanDriveSystem)

public:
	bool Create(const AActiveUnit& unit) override;

private:
	static const int scm_iNumGroups;
};
