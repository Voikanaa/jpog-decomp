#include "game/AModel.h"

#include "toshi/kernel/math/TMatrix44.h"

using Toshi::TGFXFileInstanceObject;
using Toshi::TMatrix44;

AModelReposInitData& AModelReposInitData::operator=(const AModelReposInitData&) = default;

AInstanceObj::AInstanceObj() : m_pInstance(nullptr), m_pInstanceList(nullptr)
{
}

AInstanceObj& AInstanceObj::operator=(const AInstanceObj& other) = default;
AInstanceObj::~AInstanceObj() = default;

AInstanceNode& AInstanceNode::operator=(const AInstanceNode& other) = default;

TGFXFileInstanceObject* AInstanceNode::GetInstance()
{
	return m_pInstanceObj->m_pInstance;
}

bool AInstanceNode::IsVisible()
{
	return m_pInstanceObj->m_pInstanceList == &m_pModel->m_oVisibleInstances;
}

AModel::AModel()
    : m_pFile(nullptr), m_pMainInstance(nullptr), m_iUserCount(0), m_uiID(0), m_pRootNodeOffset(nullptr),
      m_oRootNodeRotOffset(0.0f, 0.0f, 0.0f)
{
}

AModel::~AModel()
{
	delete m_pRootNodeOffset;
}

AModelInstanceData::AModelInstanceData() = default;
AModelInstanceData::AModelInstanceData(const AModelInstanceData& other) = default;
AModelInstanceData& AModelInstanceData::operator=(const AModelInstanceData& other) = default;
AModelInstanceData::~AModelInstanceData() = default;

void AModelInstanceData::GetAsMatrix(TMatrix44& matrix)
{
	matrix.Set(-m_oDirection.z * m_fModelSize, 0.0f, m_oDirection.x * m_fModelSize, 0.0f,  //
	           -m_oDirection.x * m_fModelSize, 0.0f, -m_oDirection.z * m_fModelSize, 0.0f, //
	           0.0f, -m_fModelSize, 0.0f, 0.0f,                                            //
	           m_oPosition.x, m_oPosition.y, m_oPosition.z, 1.0f);
}

TGFXFileInstanceObject* AModelInstanceData::GetSequence()
{
	return m_pInstanceNode->GetInstance();
}
