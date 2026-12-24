#pragma once

#include "game/ADrive.h"

// The drives of dinosaurs and people (SimJP.exe). ADriveGroups.h puts them together.

// Commands of the player.
class ACommandDrive : public ADrive
{
	JPOG_DECLARE_DRIVE_CLASS(ACommandDrive)

protected:
	float Need(const AActiveUnit& unit) override;
	float Avail(const AActiveUnit& unit) override;
};

JPOG_ASSERT_SIZE(ACommandDrive, 0x1C);

class ACommunicateDrive : public ADrive
{
	JPOG_DECLARE_DRIVE_CLASS(ACommunicateDrive)

protected:
	float Need(const AActiveUnit& unit) override;
	float Avail(const AActiveUnit& unit) override;
};

JPOG_ASSERT_SIZE(ACommunicateDrive, 0x1C);

class ADeadDrive : public ADrive
{
	JPOG_DECLARE_DRIVE_CLASS(ADeadDrive)

protected:
	float Need(const AActiveUnit& unit) override;
	float Avail(const AActiveUnit& unit) override;
};

JPOG_ASSERT_SIZE(ADeadDrive, 0x1C);

class ADefecateDrive : public ADrive
{
	JPOG_DECLARE_DRIVE_CLASS(ADefecateDrive)

protected:
	float Need(const AActiveUnit& unit) override;
	float Avail(const AActiveUnit& unit) override;
};

JPOG_ASSERT_SIZE(ADefecateDrive, 0x1C);

class ADefendDrive : public ADrive
{
	JPOG_DECLARE_DRIVE_CLASS(ADefendDrive)

protected:
	float Need(const AActiveUnit& unit) override;
	float Avail(const AActiveUnit& unit) override;
};

JPOG_ASSERT_SIZE(ADefendDrive, 0x1C);

// Looks for intruders every 20 seconds.
class ADefTerritoryDrive : public ADrive
{
	JPOG_DECLARE_DRIVE_CLASS(ADefTerritoryDrive)

protected:
	float Need(const AActiveUnit& unit) override;
	float Avail(const AActiveUnit& unit) override;

private:
	float m_fLastCheck; // in seconds
};

JPOG_ASSERT_SIZE(ADefTerritoryDrive, 0x20);

class ADirectiveDrive : public ADrive
{
	JPOG_DECLARE_DRIVE_CLASS(ADirectiveDrive)

protected:
	float Need(const AActiveUnit& unit) override;
	float Avail(const AActiveUnit& unit) override;
};

JPOG_ASSERT_SIZE(ADirectiveDrive, 0x1C);

class AExhaustionDrive : public ADrive
{
	JPOG_DECLARE_DRIVE_CLASS(AExhaustionDrive)

protected:
	float Need(const AActiveUnit& unit) override;
	float Avail(const AActiveUnit& unit) override;
};

JPOG_ASSERT_SIZE(AExhaustionDrive, 0x1C);

class AFleeDrive : public ADrive
{
	JPOG_DECLARE_DRIVE_CLASS(AFleeDrive)

protected:
	float Need(const AActiveUnit& unit) override;
	float Avail(const AActiveUnit& unit) override;
};

JPOG_ASSERT_SIZE(AFleeDrive, 0x1C);

// Also makes the unit eat or muster with the leader.
class AFlockDrive : public ADrive
{
	JPOG_DECLARE_DRIVE_CLASS(AFlockDrive)

protected:
	float Need(const AActiveUnit& unit) override;
	float Avail(const AActiveUnit& unit) override;
};

JPOG_ASSERT_SIZE(AFlockDrive, 0x1C);

class AHungerDrive : public ADrive
{
	JPOG_DECLARE_DRIVE_CLASS(AHungerDrive)

protected:
	float Need(const AActiveUnit& unit) override;
	float Avail(const AActiveUnit& unit) override;
};

JPOG_ASSERT_SIZE(AHungerDrive, 0x1C);

class AHurtDrive : public ADrive
{
	JPOG_DECLARE_DRIVE_CLASS(AHurtDrive)

protected:
	float Need(const AActiveUnit& unit) override;
	float Avail(const AActiveUnit& unit) override;
};

JPOG_ASSERT_SIZE(AHurtDrive, 0x1C);

class ALeaveParkDrive : public ADrive
{
	JPOG_DECLARE_DRIVE_CLASS(ALeaveParkDrive)

protected:
	float Need(const AActiveUnit& unit) override;
	float Avail(const AActiveUnit& unit) override;
};

JPOG_ASSERT_SIZE(ALeaveParkDrive, 0x1C);

class ALureDrive : public ADrive
{
	JPOG_DECLARE_DRIVE_CLASS(ALureDrive)

protected:
	float Need(const AActiveUnit& unit) override;
	float Avail(const AActiveUnit& unit) override;

private:
	float m_fAvailability; // set by Need
};

JPOG_ASSERT_SIZE(ALureDrive, 0x20);

class AMateDrive : public ADrive
{
	JPOG_DECLARE_DRIVE_CLASS(AMateDrive)

protected:
	float Need(const AActiveUnit& unit) override;
	float Avail(const AActiveUnit& unit) override;
};

JPOG_ASSERT_SIZE(AMateDrive, 0x1C);

class AMusterDrive : public ADrive
{
	JPOG_DECLARE_DRIVE_CLASS(AMusterDrive)

public:
	bool Deserialise(ASaveData& data) override;

protected:
	float Need(const AActiveUnit& unit) override;
	float Avail(const AActiveUnit& unit) override;
};

JPOG_ASSERT_SIZE(AMusterDrive, 0x1C);

class APlayDrive : public ADrive
{
	JPOG_DECLARE_DRIVE_CLASS(APlayDrive)

protected:
	float Need(const AActiveUnit& unit) override;
	float Avail(const AActiveUnit& unit) override;
};

JPOG_ASSERT_SIZE(APlayDrive, 0x1C);

class ASedateDrive : public ADrive
{
	JPOG_DECLARE_DRIVE_CLASS(ASedateDrive)

protected:
	float Need(const AActiveUnit& unit) override;
	float Avail(const AActiveUnit& unit) override;
};

JPOG_ASSERT_SIZE(ASedateDrive, 0x1C);

class ASickDrive : public ADrive
{
	JPOG_DECLARE_DRIVE_CLASS(ASickDrive)

protected:
	float Need(const AActiveUnit& unit) override;
	float Avail(const AActiveUnit& unit) override;
};

JPOG_ASSERT_SIZE(ASickDrive, 0x1C);

class ASleepDrive : public ADrive
{
	JPOG_DECLARE_DRIVE_CLASS(ASleepDrive)

protected:
	float Need(const AActiveUnit& unit) override;
	float Avail(const AActiveUnit& unit) override;
};

JPOG_ASSERT_SIZE(ASleepDrive, 0x1C);

class AStressDrive : public ADrive
{
	JPOG_DECLARE_DRIVE_CLASS(AStressDrive)

protected:
	float Need(const AActiveUnit& unit) override;
	float Avail(const AActiveUnit& unit) override;
};

JPOG_ASSERT_SIZE(AStressDrive, 0x1C);

class ATerritoryDrive : public ADrive
{
	JPOG_DECLARE_DRIVE_CLASS(ATerritoryDrive)

protected:
	float Need(const AActiveUnit& unit) override;
	float Avail(const AActiveUnit& unit) override;
};

JPOG_ASSERT_SIZE(ATerritoryDrive, 0x1C);

class AThirstDrive : public ADrive
{
	JPOG_DECLARE_DRIVE_CLASS(AThirstDrive)

protected:
	float Need(const AActiveUnit& unit) override;
	float Avail(const AActiveUnit& unit) override;
};

JPOG_ASSERT_SIZE(AThirstDrive, 0x1C);
