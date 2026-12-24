#pragma once

#include "common/layout.h"
#include "game/AUnitProxy.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/containers/TNodeList.h"

namespace Toshi
{
class TVector2;
class TVector3;
} // namespace Toshi

class ASecurityCameraComponent;

// Tells the security cameras when a dinosaur breaks out (SimJP.exe). Doesn't own the cameras.
class ASecurityManager : public Toshi::TObject
{
public:
	ASecurityManager();
	~ASecurityManager() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool Create();
	void AddCamera(ASecurityCameraComponent* camera);
	void RemoveCamera(ASecurityCameraComponent* camera);
	int GetSecurityCameraCount(); // always 0, as in the original

	// Only the first camera that sees it reports it.
	void AlertBreakout(const Toshi::TVector2& position, const Toshi::TManagedPtr<AUnitProxy>& unit);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	// These do nothing in the original either.
	void CalculateSecurityRating();
	void AlertUserOfBreakout(const Toshi::TVector3& position);

	int m_iUnused = 0; // never set in the original
	Toshi::TNodeList<Toshi::TNodeWrapper<ASecurityCameraComponent>> m_oCameras;
};

JPOG_ASSERT_SIZE(ASecurityManager, 0x18);
