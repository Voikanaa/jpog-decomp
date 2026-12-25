#pragma once

#include "game/ATargetController.h"

class ACamera;

namespace Toshi
{
class TCString;
} // namespace Toshi

// Has the camera with which the player looks at the park (SimJP.exe). The mouse points at what that sees.
class ACameraManager : public ATargetController
{
public:
	ACameraManager();
	ACameraManager(const ACameraManager&) = delete;
	ACameraManager& operator=(const ACameraManager&) = delete;
	~ACameraManager() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	static ACameraManager* TSTDCALL GetCameraManager(); // the root task's

	void RequestTargetPosition(ATarget& target) const override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override; // switches to an AWorldCamera

	ACamera* GetActiveCamera() const;
	// The new camera takes over from the old one. False if there is no such class; true if it is active already.
	bool SetCameraType(const Toshi::TClass* type);
	bool SetCameraType(const Toshi::TCString& type);
	bool SetDefaultCamera(); // the first one, an ADebugCamera

protected:
	bool OnCreate() override;
	bool OnUpdate(float deltaTime) override;
	void OnActivate() override;
	void OnDeactivate() override;

	ACamera* CreateCamera(const Toshi::TClass* type);
	void DeleteCamera(ACamera* camera);
	void SetMRUCamera(ACamera* camera); // makes it the first child task
	void SetActiveCamera(ACamera* camera);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	static ACamera* sm_poDefaultCamera;

	ACamera* m_pActiveCamera;
};
