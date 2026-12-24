#pragma once

#include "common/layout.h"
#include "game/AModel.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TNodeList.h"

// The models of the units and their instances in the scene (SimJP.exe). Users of a model that can't be seen share its
// main instance, which stays hidden; the others have one each.
class AModelRepos : public Toshi::TObject
{
public:
	AModelRepos(); // needs the renderer
	AModelRepos(const AModelRepos&) = delete;
	AModelRepos& operator=(const AModelRepos&) = delete;
	~AModelRepos() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool Create(const AModelReposInitData& data);
	void PreCacheModels(); // does nothing

	// Loads a .tmd file, unless it is loaded already. Null if that fails.
	AModel* LoadModel(const Toshi::TCString& name);
	// The nodes of the model's users become invalid. False if there is no such model.
	bool UnloadModel(unsigned int id);
	bool UnloadAllModels();
	bool UnloadAllUnusedModels();
	const AModel* GetModel(unsigned int id);
	const AModel* GetModel(const Toshi::TCString& name);

	// Adds a user, who shares the main instance. Without a parent, instances are put into the scene.
	AInstanceNode* InstantiateModel(AModel* model, Toshi::TResource* parent);
	// Removes a user. `keep` keeps their instance for the next one as long as the model has users.
	void DeInstantiateModel(AInstanceNode* node, bool keep);
	// Gives a user an instance of their own, and takes it away again. Both return the node.
	AInstanceNode* InstantiateVisibleModel(AInstanceNode* node);
	AInstanceNode* RemoveInvisibleModel(AInstanceNode* node);
	// Deletes the instances kept for later, every ten seconds. Call it once per frame.
	void PurgeInvisibleModels();
	void SetMainInstanceVisibilty(); // hides them all

	// Instances that aren't counted here.
	Toshi::TGFXFileInstanceObject* CreateNewModelInstanceDirect(unsigned int id, Toshi::TResource* parent);
	void DestroyModelInstanceDirect(Toshi::TGFXFileInstanceObject* instance);

	int GetNumVisibleInstances();
	int GetNumFreeInstances();
	int GetNumMainInstances();

	// Where the model's root is, from its unit's file.
	bool SetRootNodeOffset(AModel* model, const Toshi::TVector3& offset);
	bool SetRootNodeRotOffset(AModel* model, const Toshi::TVector3& offset);
	bool IsRootNodeSetup(AModel* model);
	const Toshi::TVector3& GetRootNodeOffset(AModel* model);
	const Toshi::TVector3& GetRootNodeRotOffset(AModel* model);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	// At most eight characters of the file's name, up to the first "_".
	bool GetBaseName(const Toshi::TCString& path, Toshi::TCString& name);
	Toshi::TCString GetUniqueName(AModel* model);

	Toshi::TNodeList<AModel> m_oModels;
	unsigned int m_uiNextID;
	int m_iNextInstance;
	Toshi::TResource* m_pFiles; // the parent of the model files
};

JPOG_ASSERT_SIZE(AModelRepos, 0x20);
