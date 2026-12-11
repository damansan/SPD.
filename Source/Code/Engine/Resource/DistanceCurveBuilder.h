#pragma once
#include "Engine/Resource/Model.h"
#include "Engine/Data/DistanceMatchData.h"

namespace DistanceCurveBuilder
{
	// 焼き込み後のクリップから、ルートの累計の道のりを作る
	DistanceCurve Build(const Model::Animation& animation, int rootNodeIndex);
}