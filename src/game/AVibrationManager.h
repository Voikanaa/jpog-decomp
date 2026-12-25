#pragma once

#include "common/abi.h"
#include "game/AInputHandler.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/math/TVector4.h"

#include <memory>

class AOptionLoadEvent;
class AOptions;

namespace jpog
{

// Something that shakes at a place, for a while.
struct Vibration : Toshi::TNodeList<Vibration>::TNode
{
	void Start(const Toshi::TVector4& position, float strength, float duration, float innerRadius, float outerRadius,
	           int type);
	bool Update(float deltaTime); // false at the end

	Toshi::TVector4 m_oPosition;
	float m_fStartStrength = 0.0f;
	float m_fStrength = 0.0f;
	float m_fDuration = 0.0f;
	float m_fTime = 0.0f;
	float m_fInnerRadius = 0.0f; // up to there the player feels all of it
	float m_fOuterRadius = 0.0f; // and from there on nothing
	int m_iType = 0;             // how it becomes weaker
};

} // namespace jpog

// Shakes the player's controller (SimJP.exe): the strongest vibration that reaches the camera counts.
class AVibrationManager : public Toshi::TTask
{
public:
	AVibrationManager();
	~AVibrationManager() override;

	Toshi::TClass& GetClass() const override;
	bool OnCreate() override;
	bool OnUpdate(float deltaTime) override;
	void OnDestroy() override;
	void OnActivate() override;
	void OnDeactivate() override;

	static AVibrationManager* TSTDCALL GetVibrationManager();

	// Up to 128 at once. Strengths go from 0 to 1. Type 1 becomes weaker evenly, 2 fast at first, others not at all.
	// The names of the parameters are ours.
	void AddVibration(const Toshi::TVector4& position, float strength, float duration, float innerRadius,
	                  float outerRadius, int type);
	void RemoveAllVibrations();
	void SetFeelerPosition(const Toshi::TVector4& position); // where the player feels them from

	// Whether it is active, "Vibration_Active".
	bool DeserialiseOptions(AOptions& options);
	bool SerialiseOptions(AOptions& options);

	static Toshi::TClass m_sClass;

protected:
	static constexpr int MAX_VIBRATIONS = 128;

	static AVibrationManager* ms_pVibrationManager;

	Toshi::TVector4 m_oFeelerPosition;                      // original +0x24
	Toshi::TInputDeviceController* m_pController = nullptr; // +0x34
	float m_fStrength = 0.0f;                               // +0x38, that the controller has now
	std::unique_ptr<jpog::Vibration[]> m_aVibrations;       // +0x3C
	Toshi::TNodeList<jpog::Vibration> m_oActive;            // +0x40
	Toshi::TNodeList<jpog::Vibration> m_oFree;              // +0x50
	Toshi::TListener<AVibrationManager, AInputHandler, AInputHandler::ControllerChangeEvent>
	    m_oControllerListener;                                                         // +0x60
	Toshi::TListener<AVibrationManager, AOptions, AOptionLoadEvent> m_oOptionListener; // +0x74

private:
	static bool TSTDCALL OnControllerChange(AVibrationManager* manager, AInputHandler* handler,
	                                        AInputHandler::ControllerChangeEvent* event);
	static bool TSTDCALL OnOptionLoad(AVibrationManager* manager, AOptions* options, AOptionLoadEvent* event);

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};
