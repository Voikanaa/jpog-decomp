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
		SETTING_ONLY_ABOVE_WATER = 0x20,
		// How large the splash of water is; large without any of them, or with the last one.
		SETTING_SMALL_SPLASH = 0x40,
		SETTING_MEDIUM_SPLASH = 0x80,
		SETTING_LARGE_SPLASH = 0x100
	};

	// What the callback gets.
	enum EffectParam : int // our names
	{
		EFFECT_LOCATOR, // its name
		EFFECT_START_SIZE,
		EFFECT_END_SIZE,
		EFFECT_AMOUNT, // 1 is 100 particles
		EFFECT_LIFE_LOST,
		EFFECT_START_COLOUR,
		EFFECT_END_COLOUR,
		EFFECT_WEIGHT,
		EFFECT_FORCE,
		EFFECT_RADIUS,
		EFFECT_SPARK_HEAD,
		EFFECT_SPARK_TAIL,
		EFFECT_SPARK_WIDTH,
		EFFECT_EMIT_TIME,
		EFFECT_EMIT_SPEED,
		EFFECT_OFFSET,
		EFFECT_DIRECTION,
		EFFECT_FLAGS,
		EFFECT_START_SIZE_RANDOM,
		EFFECT_END_SIZE_RANDOM, // not used
		EFFECT_LIFE_LOST_RANDOM,
		EFFECT_DIRECTION_RANDOM,
		EFFECT_FORCE_RANDOM,
		EFFECT_WEIGHT_RANDOM,
		NUM_EFFECT_PARAMS
	};

	class AAnimParticleSetting : public Toshi::TNodeList<AAnimParticleSetting>::TNode
	{
	public:
		AAnimParticleSetting();
		void Read(const PProperties& properties);
		void FillParams(AParams& data) const; // all but the locator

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
