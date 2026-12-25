#include "game/TreeBones.h"

#include "game/AModel.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/render/TGFXFileObject.h"
#include "toshi/render/TModel.h"
#include "toshi/render/TSkeleton.h"
#include "toshi/render/TSkeletonInstance.h"

#include <cmath>

using namespace Toshi;

std::vector<jpog::TreeBone> jpog::FindTreeBones(AModelInstanceData& model)
{
	std::vector<TreeBone> trees;
	TSkeletonInstance* instance = model.GetSequence()->GetModelInstance()->GetSkeletonInstance();
	if (instance == nullptr)
		return trees;
	TSkeleton& skeleton = *instance->GetSkeleton();
	const TCString prefix("t_");
	for (int i = 0; i < skeleton.GetBoneCount(); ++i)
	{
		const char* boneName = skeleton.GetBone(i)->GetResourceName().GetName();
		if (prefix.CompareNoCase(boneName, prefix.Length()) != 0)
			continue;
		int end = prefix.Length();
		while (boneName[end] != '\0' && (boneName[end] < '0' || boneName[end] > '9'))
			++end;
		TreeBone tree;
		tree.m_sTree.Copy(boneName + prefix.Length(), end - prefix.Length());

		TMatrix44 transform;
		model.GetSequence()->GetTransformObject()->GetLocalMatrix(transform);
		TMatrix44 matrix;
		matrix.Multiply(transform, GetBaseTransform(*skeleton.GetBone(i)));
		tree.m_oPosition = TVector3(matrix(3, 0), matrix(3, 1), matrix(3, 2));
		tree.m_fAngle =
		    static_cast<float>(std::atan2(static_cast<double>(matrix(0, 0)), static_cast<double>(matrix(0, 2))));
		TMath::NormaliseAngle(tree.m_fAngle);
		trees.push_back(tree);
	}
	return trees;
}
