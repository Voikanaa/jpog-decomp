#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/math/TVector4.h"
#include "toshi/render/TResource.h"

// The nodes of the scene graph (TRenderInterface.dll): resources below a TScene that are updated and
// rendered with it. A node's children are rendered by the node itself.
namespace Toshi
{

class TMesh;
class TScene;
class TTerrainInterface;

// Repeats what every node class has to declare.
#define JPOG_DECLARE_SCENE_CLASS() \
public: \
	TClass& GetClass() const override; \
	TRENDER_DATA static TClass m_sClass; \
\
private: \
	static TObject* TSTDCALL CreateObject(); \
	static TObject* TSTDCALL CreateObjectInPlace(void* memory); \
	static void TSTDCALL InitialiseStatic(); \
	static void TSTDCALL DeinitialiseStatic(); \
\
public:

class TSceneObject : public TResource
{
	JPOG_DECLARE_SCENE_CLASS()

	static constexpr unsigned int FLAG_VISIBLE = 2; // our name; without it, neither it nor its children are rendered

	TSceneObject();
	~TSceneObject() override;

	// Each calls the same function of its children that are scene objects.
	virtual bool Update(TScene& scene);
	virtual bool Render(TScene& scene);
	virtual bool Recurse(TScene& scene); // counts the children that are not in the scene
	virtual void GetLocalMatrix(TMatrix44& matrix);

	void GetWorldMatrix(TMatrix44& matrix); // always the identity
	unsigned int GetFlags();
	unsigned int SetFlags(unsigned int flags); // returns the new ones

private:
	unsigned int m_uiFlags;
};

JPOG_ASSERT_SIZE(TSceneObject, 0x34);

// An empty node, used as a parent.
class TNullSceneResource : public TSceneObject
{
	JPOG_DECLARE_SCENE_CLASS()

	TNullSceneResource();
	~TNullSceneResource() override;
};

// A rotation, which is given as a quaternion or as Euler angles, with a translation and a scale; or a matrix.
class TTransformData
{
public:
	enum MODE : int // our names
	{
		MODE_QUATERNION,
		MODE_EULER,
		MODE_MATRIX,
	};
	enum EROT : int // our names
	{
		EROT_X,
		EROT_Y,
		EROT_Z,
	};

	union Rotation // which one is valid depends on the mode
	{
		Rotation() : oMatrix() {}
		Rotation(const Rotation& other) : oMatrix(other.oMatrix) {}
		Rotation& operator=(const Rotation& other)
		{
			oMatrix = other.oMatrix;
			return *this;
		}

		TMatrix44 oMatrix;
		TQuaternion oQuat;
		TVector3 oEuler;
	};

	Rotation m_uRotation;
	MODE m_eMode;
	TVector3 m_oTranslate;
	TVector3 m_oScale;
	unsigned char m_aEulerOrder[3]; // EROTs, in the order they are applied
};

JPOG_ASSERT_SIZE(TTransformData, 0x60);

// Moves, turns and scales what its children draw. They do that themselves, with Push and Pop.
class TTransformObject : public TSceneObject
{
	JPOG_DECLARE_SCENE_CLASS()

	TTransformObject();
	// Copies the transform only.
	TTransformObject(const TTransformObject& other);
	TTransformObject& operator=(const TTransformObject& other);
	~TTransformObject() override;

	void GetLocalMatrix(TMatrix44& matrix) override;
	virtual bool RenderOld(TScene& scene); // renders the children with this transform

	// Adds the transform to the scene's matrices and to the current render context, or takes it away again.
	void Push(TScene& scene);
	void Pop(TScene& scene);

	TTransformData::MODE GetMode();
	TTransformData::MODE SetMode(TTransformData::MODE mode); // returns the old one
	const TQuaternion& GetQuat();
	const TVector3& GetEuler();
	const TMatrix44& GetMatrix();
	const TVector3& GetTranslate();
	const TVector3& GetScale(); // not used in matrix mode
	// The first three set the mode too.
	void SetQuat(const TQuaternion& quat);
	void SetEuler(const TVector3& angles);
	void SetMatrix(const TMatrix44& matrix);
	void SetEulerOrder(TTransformData::EROT first, TTransformData::EROT second, TTransformData::EROT third);
	void SetTranslate(const TVector3& translate);
	void SetScale(const TVector3& scale);
	void SetScale(float x, float y, float z);
	void SetScale(float scale);

private:
	TTransformData m_oData;
};

JPOG_ASSERT_SIZE(TTransformObject, 0x94);

// Lights its children with its own lights instead of the renderer's.
class TLightingNode : public TSceneObject
{
	JPOG_DECLARE_SCENE_CLASS()

	TLightingNode();
	~TLightingNode() override;

	bool Render(TScene& scene) override;

	const TMatrix44& GetLightDirectionMatrix() const;
	void SetLightDirectionMatrix(const TMatrix44& matrix);
	const TMatrix44& GetLightColourMatrix() const;
	void SetLightColourMatrix(const TMatrix44& matrix);
	const TVector4& GetAmbientColour() const;
	void SetAmbientColour(const TVector4& colour);
	void SetAmbientColour(float red, float green, float blue);

private:
	TMatrix44 m_oLightDirection; // as in TRenderInterface
	TMatrix44 m_oLightColour;
	TVector4 m_oAmbientColour;
};

JPOG_ASSERT_SIZE(TLightingNode, 0xC4);

// Draws a mesh, with the transform of its parent if that is a TTransformObject.
class TSceneSysMesh : public TSceneObject
{
	JPOG_DECLARE_SCENE_CLASS()

	TSceneSysMesh();
	~TSceneSysMesh() override;

	bool Render(TScene& scene) override;
	virtual bool Create(TMesh* mesh);
	using TResource::Create;

	TMesh* GetMesh();
	bool SetMesh(TMesh* mesh);

private:
	TMesh* m_pMesh;
};

JPOG_ASSERT_SIZE(TSceneSysMesh, 0x38);

// Holds a terrain, but doesn't draw it.
class TTerrainObject : public TSceneObject
{
	JPOG_DECLARE_SCENE_CLASS()

	TTerrainObject();
	~TTerrainObject() override;

	bool Render(TScene& scene) override;
	virtual bool Create(TTerrainInterface* terrain);
	using TResource::Create;

	TTerrainInterface* GetTerrain();
	bool SetTerrain(TTerrainInterface* terrain);

private:
	TTerrainInterface* m_pTerrain;
};

JPOG_ASSERT_SIZE(TTerrainObject, 0x38);

class TJPShadowFudgeNode : public TSceneObject
{
	JPOG_DECLARE_SCENE_CLASS()

	TJPShadowFudgeNode();
	~TJPShadowFudgeNode() override;

	bool Render(TScene& scene) override;
};

} // namespace Toshi
