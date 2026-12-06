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

	// ‹——£ƒJ[ƒu‚ÌT‚¦
	std::map<std::pair<const Model*, std::string>, DistanceCurve> curveCache;

	// T‚¦‚ª‚ ‚ê‚Î•Ô‚µA–³‚¯‚ê‚Îì‚Á‚ÄT‚¦‚é
	const DistanceCurve& GetCurve(const Model& model, const Model::Animation& animation);
};