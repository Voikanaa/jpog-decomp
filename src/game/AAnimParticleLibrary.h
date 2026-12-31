#pragma once

#include "common/abi.h"
#include "game/AAnimBreakpoint.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/math/TVector4.h"
#include "toshi/kernel/strings/TCString.h"

class PProperties;

// The named particle effects of Data/Particle/dinopar.ini (SimJP.exe), such as "Medium_Splash".
class AAnimParticleLibrary
{
public:
	// How fast the particles of a splash come out.
	enum EmitSpeed : int // our names
	{
		EMIT_AT_ONCE,
		EMIT_LINEAR,
		EMIT_SQUARE,
		EMIT_INVERSE_SQUARE,
		EMIT_CUBE,
		EMIT_INVERSE_CUBE
	};

	enum SettingFlags : unsigned int // our names
	{
		SETTING_OFFSET_IN_WORLD = 0x1, // m_vOffset isn't relative to the locator
		SETTING_DIRECTION_IN_WORLD = 0x2,
		SETTING_SPLASH_IN_WATER = 0x4, // a splash of water instead when it is under water
		SETTING_ONLY_IN_DRY = 0x8,
		SETTING_ONLY_IN_WET = 0x10,
		SETTING_ONLY_ABOVE_WATER = 0x20
	};

	class AAnimParticleSetting : public Toshi::TNodeList<AAnimParticleSetting>::TNode
	{
	public:
		AAnimParticleSetting();
		void Read(const PProperties& properties);

		AAnimFnPtrWrapper m_oCallback; // of the unit whose animation has the effect
		Toshi::TCString m_sName;
		int m_iNumParticles = 10;
		unsigned int m_uiFlags = 0;
		// What is added to the values below by chance.
		float m_fStartSizeRandom = 0.0f;
		float m_fEndSizeRandom = 0.0f;
		float m_fLifeLostRandom = 0.0f;
		float m_fDirectionRandom = 0.0f;
		float m_fForceRandom = 0.0f;
		float m_fWeightRandom = 0.0f;
		Toshi::TVector4 m_vStartColour; // 1 is full
		Toshi::TVector4 m_vEndColour;
		float m_fWeight = 1.0f;
		float m_fEjectForce = 1.0f;
		float m_fEjectRadius = 1.0f;
		float m_fStartSize = 1.0f;
		float m_fEndSize = 2.0f;
		float m_fLifeLostPerSecond = 1.2f;
		float m_fEmitTime = 0.0f; // seconds
		bool m_bLoop = false;
		bool m_bConstant = false;
		float m_fSparkHead = 1.0f;
		float m_fSparkTail = 3.0f;
		float m_fSparkWidth = 0.5f;
		Toshi::TVector3 m_vDirection;
		Toshi::TVector3 m_vOffset; // from the locator
		EmitSpeed m_eEmitSpeed = EMIT_AT_ONCE;
	};

	AAnimParticleLibrary();
	~AAnimParticleLibrary();

	// False if the file can't be read.
	bool Create(const Toshi::TCString& fileName);
	// Null if there is none. The last one of the file counts; the case doesn't matter.
	AAnimParticleSetting* GetSetting(const Toshi::TCString& name);

private:
	Toshi::TNodeList<AAnimParticleSetting> m_oSettings;
};
