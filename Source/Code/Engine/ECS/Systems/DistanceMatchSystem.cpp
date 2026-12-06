#include "DistanceMatchSystem.h"

#include "tracy/Tracy.hpp"
#include "Engine/ECS/Components/SkinnedMeshComponent.h"
#include "Engine/ECS/Components/AnimatorComponent.h"
#include "Engine/ECS/Components/TransformComponent.h"
#include "Engine/ECS/Components/DistanceMatchComponent.h"
#include "Engine/Resource/DistanceCurveBuilder.h"

#include <cmath>
#include <algorithm>

namespace
{
	// 1フレームでこれより大きく動いたら、ワープとみなして距離に足さない
	constexpr float kTeleportDistance = 2.0f;

	// 1フレームで進める量を、通常再生の何倍までにするか
	constexpr float kMinPlayRate = 0.75f;
	constexpr float kMaxPlayRate = 2.0f;
}

void DistanceMatchSystem::Update(entt::registry& registry, float elapsedTime)
{
	ZoneScoped;

	auto view = registry.view<SkinnedMeshComponent, AnimatorComponent, TransformComponent, DistanceMatchComponent>();
	for (auto entity : view)
	{
		auto& skinned = view.get<SkinnedMeshComponent>(entity);
		auto& animator = view.get<AnimatorComponent>(entity);
		auto& transform = view.get<TransformComponent>(entity);
		auto& match = view.get<DistanceMatchComponent>(entity);

		// ---- ここから下は、状態に関わらず毎フレーム行う ----

		// このフレームで進んだ水平距離
		float frameDistance = 0.0f;
		if (match.hasLastPosition)
		{
			const float dx = transform.position.x - match.lastPosition.x;
			const float dz = transform.position.z - match.lastPosition.z;
			frameDistance = std::sqrt(dx * dx + dz * dz);
			if (frameDistance > kTeleportDistance) frameDistance = 0.0f;
		}
		match.lastPosition = transform.position;
		match.hasLastPosition = true;

		// クリップが始まったら0から数え直す
		match.traveledDistance = animator.clipStarted ? 0.0f : match.traveledDistance + frameDistance;

		// 今のクリップで距離合わせをするかは、毎フレーム決め直す
		match.active = false;

		// ---- ここから下は、距離合わせをするときだけ ----

		if (!match.enabled || !skinned.model || skinned.modelPath.empty()) continue;

		// モデルごとの設定を読む(無いのが普通なのでログは出さない)
		const DistanceMatchData& data = dataCache.GetOrLoad(DistanceMatchData::GetFilePath(skinned.modelPath),
			[](DistanceMatchData& d, const nlohmann::json& j) { d.FromJson(j); }, JsonMissingLog::Silent);

		const DistanceMatchClipSetting* setting = data.Find(animator.currentAnimation);

		// 今は Start だけ(Stop は手順9)
		if (!setting || setting->mode != DistanceMatchMode::Start) continue;

		// 再生に使っているクリップを探す(AnimationSystem と同じ選び方)
		const Model::Animation* animation = nullptr;
		for (const auto& anim : skinned.model->GetPlaybackAnimations(animator.usePreview))
		{
			if (anim.name == animator.currentAnimation) { animation = &anim; break; }
		}
		if (!animation) continue;

		const DistanceCurve& curve = GetCurve(*skinned.model, *animation);
		if (!curve.IsValid()) continue;

		// 距離から求めた時刻を、今の時刻から通常再生の min〜max 倍の範囲に収める
		const float targetTime = curve.TimeAtDistance(match.traveledDistance);
		const float currentTime = animator.animationTime;
		match.matchedTime = std::clamp(targetTime,
			currentTime + elapsedTime * kMinPlayRate,
			currentTime + elapsedTime * kMaxPlayRate);
		match.active = true;

		// 再生位置を指定する
		animator.hasTimeOverride = true;
		animator.timeOverride = match.matchedTime;
	}
}

// 控えがあれば返し、無ければ作って控える
const DistanceCurve& DistanceMatchSystem::GetCurve(const Model& model, const Model::Animation& animation)
{
	const auto key = std::make_pair(&model, animation.name);

	auto it = curveCache.find(key);
	if (it != curveCache.end()) return it->second;

	DistanceCurve curve = DistanceCurveBuilder::Build(animation, model.GetRootNodeIndex());
	return curveCache.emplace(key, std::move(curve)).first->second;
}