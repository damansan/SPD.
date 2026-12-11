#pragma once
#include "entt.hpp"
#include "Engine/Core/JsonFileCache.h"
#include "Engine/Data/DistanceMatchData.h"
#include "Engine/Resource/Model.h"
#include <map>
#include <string>
#include <utility>

class DistanceMatchSystem
{
public:
	void Update(entt::registry& registry, float elapsedTime);

private:
	JsonFileCache<DistanceMatchData> dataCache;

	// 距離カーブの控え
	std::map<std::pair<const Model*, std::string>, DistanceCurve> curveCache;

	// 控えがあれば返し、無ければ作って控える
	const DistanceCurve& GetCurve(const Model& model, const Model::Animation& animation);
};