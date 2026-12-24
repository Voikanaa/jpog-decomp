#pragma once

#include "common/abi.h"
#include "game/AParam.h"
#include "toshi/kernel/containers/TNodeList.h"

class AAnimBreakpoint;
class JPOG_MULTIPLE_INHERITANCE AVisibleUnit;

namespace Toshi
{
class TCString;
} // namespace Toshi

// What a unit does at a breakpoint.
struct AAnimFnPtrWrapper
{
	using Method = void (AVisibleUnit::*)(const AAnimBreakpoint* breakpoint); // our names

	AAnimFnPtrWrapper(Method method = nullptr) : m_pMethod(method) {}
	AAnimFnPtrWrapper(const AAnimFnPtrWrapper& other) = default;
	AAnimFnPtrWrapper& operator=(const AAnimFnPtrWrapper& other);

	Method m_pMethod;
};

// A time in an animation at which something happens (SimJP.exe), such as the sound of a footstep.
class AAnimBreakpoint : public Toshi::TNodeList<AAnimBreakpoint>::TNode
{
public:
	AAnimBreakpoint();
	// Copies aren't in a list.
	AAnimBreakpoint(const AAnimBreakpoint& other);
	AAnimBreakpoint& operator=(const AAnimBreakpoint& other);
	~AAnimBreakpoint();

	void SetBPData(unsigned char type, float time, const AParams& userData, const AAnimFnPtrWrapper& callback);
	void ExecuteCallback(AVisibleUnit& unit);

	unsigned char GetType() const;
	float GetBPTime() const;
	const AParams& GetUserData() const;

	// "generic", "footstep" or "sound"; 3 for any other name.
	static unsigned char TSTDCALL GetTypeForName(const Toshi::TCString& name);

private:
	static const char* s_szTypeNames[3];

	unsigned char m_uiType;
	float m_fTime;
	AParams m_oUserData;
	AAnimFnPtrWrapper m_oCallback;
};
