#include "DistanceCurveBuilder.h"
#include <cmath>

namespace
{
	// 1キーでこれ以下しか動いていなければ「止まっている」とみなす
	constexpr float kStillEpsilon = 0.001f;
}

DistanceCurve DistanceCurveBuilder::Build(const Model::Animation& animation, int rootNodeIndex)
{
	DistanceCurve curve;

	// ルートが無い・キーが足りないなら空のまま(距離0のクリップ扱い)
	if (rootNodeIndex < 0 || rootNodeIndex >= (int)animation.nodeAnims.size()) return curve;
	const auto& keys = animation.nodeAnims[rootNodeIndex].positionKeyframes;
	if (keys.size() < 2) return curve;

	curve.times.reserve(keys.size());
	curve.distances.reserve(keys.size());

	// 最初のキーは距離0
	float total = 0.0f;
	curve.times.push_back(keys[0].seconds);
	curve.distances.push_back(0.0f);
	curve.moveEndTime = keys[0].seconds;

	for (size_t i = 1; i < keys.size(); ++i)
	{
		// 水平方向(XZ)の移動量だけを足す(上下の揺れは距離に含めない)
		const float dx = keys[i].value.x - keys[i - 1].value.x;
		const float dz = keys[i].value.z - keys[i - 1].value.z;
		const float step = std::sqrt(dx * dx + dz * dz);

		total += step;
		curve.times.push_back(keys[i].seconds);
		curve.distances.push_back(total);

		// まだ動いているなら、移動の終わりを更新する
		if (step > kStillEpsilon) curve.moveEndTime = keys[i].seconds;
	}

	curve.totalDistance = total;
	return curve;
}