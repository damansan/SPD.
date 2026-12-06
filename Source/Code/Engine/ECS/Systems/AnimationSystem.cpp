#include "AnimationSystem.h"
#include <cmath>
#include "tracy/Tracy.hpp"
#include "Engine/Resource/SkeletonUtils.h"
#include "Engine/ECS/Components/TransformComponent.h"
#include "Engine/ECS/Components/MovementComponent.h"

// 更新
void AnimationSystem::Update(
	entt::registry& registry,
	float elapsedTime)
{
	ZoneScoped;

	auto view = registry.view<AnimatorComponent, SkinnedMeshComponent>();
	view.each(
		[&](auto entity,
			AnimatorComponent& animator,
			SkinnedMeshComponent& skinned)
		{
			ZoneScopedN("AnimationSystem::Entity");

			// 再生位置の指定は、このフレームだけ有効
			const bool  hasTimeOverride = animator.hasTimeOverride;
			const float timeOverride = animator.timeOverride;
			animator.hasTimeOverride = false;

			// モデルが無効なら何もしない
			if (!skinned.model) return;

			// Inspector に実際に使っているルートノードを表示する
			const int rootMotionNodeIndex = skinned.model->GetRootNodeIndex();
			animator.activeRootMotionNode = (rootMotionNodeIndex >= 0) ? skinned.model->GetRootNodeName() : "";

			if (!animator.isPlaying)
			{
				// 止まっている間は、何も通過していない
				animator.stepFromTime = animator.animationTime;
				animator.stepToTime = animator.animationTime;
				animator.stepWrapped = false;

				// ポーズが動いていないので、次に切り替えたときの差の速さは0にする
				animator.lastElapsedTime = 0.0f;
				return;
			}

			// 遷移した直後か(今のポーズを作った後で、直前のポーズとの差を求める)
			const bool beginBlend = animator.blendSnapshotPending;
			animator.blendSnapshotPending = false;

			const auto& animations = skinned.model->GetPlaybackAnimations(animator.usePreview);
			if (animations.empty()) return;

			// 再生するクリップを決める
			int animIndex = FindAnimationIndex(animations, animator.currentAnimation);
			if (animIndex < 0)
			{
				animIndex = 0;
				animator.currentAnimation = animations[0].name;
			}
			const auto& animation = animations[animIndex];

			// 時間を進める
			const ClipTimeStep step = hasTimeOverride
				? SetClipTime(animator, animation, timeOverride)
				: AdvanceClipTime(animator, animation, elapsedTime);

			// どこまで進んだか
			animator.normalizedTime = (animation.secondsLength > 0.0f)
				? animator.animationTime / animation.secondsLength
				: 0.0f;

			// 今回再生した区間を残す
			animator.stepFromTime = animator.clipStarted ? -1.0f : step.oldTime;
			animator.stepToTime = step.newTime;
			animator.stepWrapped = step.wrapped;
			animator.clipStarted = false;

			// ルートモーションの移動量
			animator.rootMotionDelta = (rootMotionNodeIndex >= 0) 
				? CalcRootMotionDelta(*skinned.model, animation, rootMotionNodeIndex, step.oldTime, step.newTime)
				: DirectX::XMFLOAT3{ 0.0f, 0.0f, 0.0f };

			// ポーズを作る
			CalcBoneTransforms(
				*skinned.model, animation, animator.animationTime,
				skinned.localPositions, skinned.localRotations, skinned.localScales,
				rootMotionNodeIndex);

			// ルートモーション由来の速度
			auto* transform = registry.try_get<TransformComponent>(entity);
			auto* movement = registry.try_get<MovementComponent>(entity);

			RootMotionVelocity velocity;
			if (animator.useRootMotion && rootMotionNodeIndex >= 0 && elapsedTime > 0.0f && transform && movement)
			{
				velocity.value = ToWorldVelocity(animator.rootMotionDelta, *transform, elapsedTime, animator.useRootMotionY);
				velocity.valid = true;
				velocity.writeY = animator.useRootMotionY;
			}

			// Inertialization：遷移した直後なら差を求め、ブレンド中は差を足す
			if (animator.isBlending)
			{
				if (beginBlend)
				{
					BeginInertialization(animator, skinned);
				}
				if (animator.isBlending)
				{
					ApplyInertialization(animator, skinned, elapsedTime);
				}
			}

			// 今回出したポーズを控える(IK を掛ける前。次の遷移で差を求めるのに使う)
			animator.prevPosePositions.swap(animator.lastPosePositions);
			animator.prevPoseRotations.swap(animator.lastPoseRotations);
			animator.lastPosePositions = skinned.localPositions;
			animator.lastPoseRotations = skinned.localRotations;
			animator.lastElapsedTime = elapsedTime;

			// 速度を書く
			if (velocity.valid && movement)
			{
				movement->velocity.x = velocity.value.x;
				movement->velocity.z = velocity.value.z;
				if (velocity.writeY) movement->velocity.y = velocity.value.y;
			}

			// スキニング
			SkeletonUtils::CalcGlobalTransforms(
				skinned.model->GetNodes(), skinned.localPositions, skinned.localRotations, skinned.localScales,
				skinned.nodeGlobalTransforms);

			SkeletonUtils::CalcSkinningMatrices(
				*skinned.model, skinned.nodeGlobalTransforms, skinned.boneTransforms);
		});
}

// 時間を進めずに、指定した時刻のポーズだけ計算する
void AnimationSystem::EvaluatePose(entt::registry& registry)
{
	ZoneScoped;

	auto view = registry.view<AnimatorComponent, SkinnedMeshComponent>();
	view.each(
		[&](auto entity, AnimatorComponent& animator, SkinnedMeshComponent& skinned)
		{
			if (!skinned.model) return;

			// Inspector に実際に使っているルートノードを表示する
			const int rootMotionNodeIndex = skinned.model->GetRootNodeIndex();
			animator.activeRootMotionNode = (rootMotionNodeIndex >= 0) ? skinned.model->GetRootNodeName() : "";

			const auto& animations = skinned.model->GetPlaybackAnimations(animator.usePreview);
			if (animations.empty()) return;

			int animIndex = FindAnimationIndex(animations, animator.currentAnimation);
			if (animIndex < 0) return;

			const auto& animation = animations[animIndex];

			// どこまで進んだか
			animator.normalizedTime = (animation.secondsLength > 0.0f)
				? animator.animationTime / animation.secondsLength
				: 0.0f;

			CalcBoneTransforms(
				*skinned.model, animation, animator.animationTime, 
				skinned.localPositions, skinned.localRotations, skinned.localScales,
				rootMotionNodeIndex);

			SkeletonUtils::CalcGlobalTransforms(
				skinned.model->GetNodes(), skinned.localPositions, skinned.localRotations, skinned.localScales,
				skinned.nodeGlobalTransforms);

			SkeletonUtils::CalcSkinningMatrices(
				*skinned.model, skinned.nodeGlobalTransforms, skinned.boneTransforms);
		});
}

// 名前からクリップの番号を探す
int AnimationSystem::FindAnimationIndex(const std::vector<Model::Animation>& animations, const std::string& name)
{
	for (int i = 0; i < (int)animations.size(); i++)
	{
		if (animations[i].name == name) return i;
	}
	return -1;
}

// クリップの時間を1フレーム分進める
AnimationSystem::ClipTimeStep AnimationSystem::AdvanceClipTime(AnimatorComponent& animator, const Model::Animation& animation, float elapsedTime)
{
	const float length = animation.secondsLength;

	ClipTimeStep step;
	step.oldTime = animator.animationTime;

	animator.animationTime += elapsedTime * animator.playSpeed * animator.speedCurveMultiplier;

	if (animator.loop)
	{
		// ループ：終わりを越えたら、越えた分だけ頭から
		if (animator.animationTime > length)
		{
			animator.animationTime -= length;
			animator.isEnd = false;
			step.wrapped = true;
		}
	}
	else
	{
		// ループしない：終わりで止める
		if (animator.animationTime >= length)
		{
			animator.animationTime = length;
			animator.isPlaying = false;
			animator.isEnd = true;
		}
	}

	step.newTime = animator.animationTime;
	return step;
}

// 指定された時刻にする
AnimationSystem::ClipTimeStep AnimationSystem::SetClipTime(AnimatorComponent& animator, const Model::Animation& animation, float time)
{
	const float length = animation.secondsLength;

	ClipTimeStep step;
	step.oldTime = animator.animationTime;

	// 前にだけ進める。終わりは越えない
	float newTime = (std::max)(time, animator.animationTime);
	newTime = (std::min)(newTime, length);
	animator.animationTime = newTime;

	// 終わりに届いたら、時間で再生したときと同じく止める
	if (!animator.loop && newTime >= length)
	{
		animator.isPlaying = false;
		animator.isEnd = true;
	}

	step.newTime = newTime;
	step.wrapped = false; // 指定でループすることは無い
	return step;
}

// ルートモーションのローカルの移動量を、ワールドの速度に変換する
DirectX::XMFLOAT3 AnimationSystem::ToWorldVelocity(const DirectX::XMFLOAT3& localDelta, const TransformComponent& transform, float elapsedTime, bool useY)
{
	DirectX::XMMATRIX rotationMatrix = DirectX::XMMatrixRotationRollPitchYaw(
		transform.rotation.x, transform.rotation.y, transform.rotation.z);

	DirectX::XMFLOAT3 worldDelta;
	DirectX::XMStoreFloat3(&worldDelta,
		DirectX::XMVector3TransformNormal(DirectX::XMLoadFloat3(&localDelta), rotationMatrix));

	return {
		worldDelta.x / elapsedTime,
		useY ? worldDelta.y / elapsedTime : 0.0f,
		worldDelta.z / elapsedTime };
}


// 差が0へ減っていく曲線を作る
InertialCurve AnimationSystem::MakeInertialCurve(float x0, float v0, float duration)
{
	InertialCurve curve;

	// 差が無い・時間が無いなら、ずっと0の曲線にする
	if (x0 <= 0.0f || duration <= 0.0f)
	{
		return curve;
	}

	// 差を広げる向きの速さは使わない
	v0 = (std::min)(v0, 0.0f);

	// 縮める向きに速すぎるときは、0を越えないように時間を縮める
	if (v0 < 0.0f)
	{
		duration = (std::min)(duration, -5.0f * x0 / v0);
	}

	const float t1 = duration;
	const float t1_2 = t1 * t1;
	const float t1_3 = t1_2 * t1;
	const float t1_4 = t1_3 * t1;
	const float t1_5 = t1_4 * t1;

	// 始まりの加速度
	const float a0 = (std::max)(0.0f, (-8.0f * v0 * t1 - 20.0f * x0) / t1_2);

	curve.x0 = x0;
	curve.v0 = v0;
	curve.a0 = a0;
	curve.duration = duration;

	// 終わりで「値0・傾き0・加速度0」になる係数
	curve.A = -(a0 * t1_2 + 6.0f * v0 * t1 + 12.0f * x0) / (2.0f * t1_5);
	curve.B = (3.0f * a0 * t1_2 + 16.0f * v0 * t1 + 30.0f * x0) / (2.0f * t1_4);
	curve.C = -(3.0f * a0 * t1_2 + 12.0f * v0 * t1 + 20.0f * x0) / (2.0f * t1_3);

	return curve;
}

// 経過時間 t での差を求める
float AnimationSystem::EvaluateInertialCurve(const InertialCurve& curve, float t)
{
	if (curve.x0 <= 0.0f || t >= curve.duration)
	{
		return 0.0f;
	}

	const float t2 = t * t;
	const float t3 = t2 * t;
	const float t4 = t3 * t;
	const float t5 = t4 * t;

	const float x = curve.A * t5 + curve.B * t4 + curve.C * t3
		+ 0.5f * curve.a0 * t2 + curve.v0 * t + curve.x0;

	// 計算の誤差で、わずかに0を下回るのを防ぐ
	return (std::max)(0.0f, x);
}

// 直前に出したポーズと、今のポーズの差を求める
void AnimationSystem::BeginInertialization(AnimatorComponent& animator, const SkinnedMeshComponent& skinned)
{
	const size_t count = skinned.localPositions.size();

	// 直前に出したポーズが無い、またはボーン数が違うなら、差を使わない
	if (animator.lastPosePositions.size() != count || animator.lastPoseRotations.size() != count)
	{
		animator.isBlending = false;
		return;
	}

	// 2フレーム前のポーズがあれば、差の速さも求める
	const bool hasPrev =
		animator.prevPosePositions.size() == count &&
		animator.prevPoseRotations.size() == count &&
		animator.lastElapsedTime > 0.0f;

	animator.inertialOffsets.resize(count);
	animator.blendElapsed = 0.0f;

	for (size_t i = 0; i < count; i++)
	{
		InertialBoneOffset& offset = animator.inertialOffsets[i];

		// 位置：差のベクトルを「向き」と「長さ」に分ける
		const DirectX::XMVECTOR target = DirectX::XMLoadFloat3(&skinned.localPositions[i]);
		const DirectX::XMVECTOR diff = DirectX::XMVectorSubtract(DirectX::XMLoadFloat3(&animator.lastPosePositions[i]), target);
		const float length = DirectX::XMVectorGetX(DirectX::XMVector3Length(diff));

		if (length > 1.0e-6f)
		{
			const DirectX::XMVECTOR dir = DirectX::XMVectorScale(diff, 1.0f / length);
			DirectX::XMStoreFloat3(&offset.positionDir, dir);

			// 2フレーム前の差を、同じ向きに投影して比べる
			float speed = 0.0f;
			if (hasPrev)
			{
				const DirectX::XMVECTOR prevDiff = DirectX::XMVectorSubtract(DirectX::XMLoadFloat3(&animator.prevPosePositions[i]), target);
				const float prevLength = DirectX::XMVectorGetX(DirectX::XMVector3Dot(prevDiff, dir));
				speed = (length - prevLength) / animator.lastElapsedTime;
			}
			offset.position = MakeInertialCurve(length, speed, animator.blendTime);
		}
		else
		{
			offset.position = InertialCurve{};
		}

		// 回転：差のクォータニオンを「軸」と「角度」に分ける
		const DirectX::XMVECTOR targetRot = DirectX::XMLoadFloat4(&skinned.localRotations[i]);
		const DirectX::XMVECTOR targetInv = DirectX::XMQuaternionInverse(targetRot);

		// 差 = 直前 × 今の逆
		DirectX::XMFLOAT4 q;
		DirectX::XMStoreFloat4(&q, DirectX::XMQuaternionMultiply(targetInv, DirectX::XMLoadFloat4(&animator.lastPoseRotations[i])));

		// 遠回りにならないように、w を正にそろえる
		if (q.w < 0.0f) { q.x = -q.x; q.y = -q.y; q.z = -q.z; q.w = -q.w; }

		const float sinHalf = sqrtf(q.x * q.x + q.y * q.y + q.z * q.z);
		const float angle = 2.0f * atan2f(sinHalf, q.w);

		if (sinHalf > 1.0e-6f)
		{
			const DirectX::XMFLOAT3 axis{ q.x / sinHalf, q.y / sinHalf, q.z / sinHalf };
			offset.rotationAxis = axis;

			// 2フレーム前の差を、同じ軸まわりの角度に直して比べる
			float speed = 0.0f;
			if (hasPrev)
			{
				DirectX::XMFLOAT4 p;
				DirectX::XMStoreFloat4(&p, DirectX::XMQuaternionMultiply(targetInv, DirectX::XMLoadFloat4(&animator.prevPoseRotations[i])));
				if (p.w < 0.0f) { p.x = -p.x; p.y = -p.y; p.z = -p.z; p.w = -p.w; }

				const float prevAngle = 2.0f * atan2f(p.x * axis.x + p.y * axis.y + p.z * axis.z, p.w);
				speed = (angle - prevAngle) / animator.lastElapsedTime;
			}
			offset.rotation = MakeInertialCurve(angle, speed, animator.blendTime);
		}
		else
		{
			offset.rotation = InertialCurve{};
		}
	}
}

// 今のポーズに、経過時間ぶん減った差を足す
void AnimationSystem::ApplyInertialization(AnimatorComponent& animator, SkinnedMeshComponent& skinned, float elapsedTime)
{
	const size_t count = skinned.localPositions.size();
	if (animator.inertialOffsets.size() != count)
	{
		animator.isBlending = false;
		return;
	}

	animator.blendElapsed += elapsedTime;
	const float t = animator.blendElapsed;

	for (size_t i = 0; i < count; i++)
	{
		const InertialBoneOffset& offset = animator.inertialOffsets[i];

		// 位置：今の位置 ＋ 向き × 減った長さ
		const float length = EvaluateInertialCurve(offset.position, t);
		if (length > 0.0f)
		{
			DirectX::XMStoreFloat3(&skinned.localPositions[i],
				DirectX::XMVectorAdd(
					DirectX::XMLoadFloat3(&skinned.localPositions[i]),
					DirectX::XMVectorScale(DirectX::XMLoadFloat3(&offset.positionDir), length)));
		}

		// 回転：減った角度の差 × 今の回転
		const float angle = EvaluateInertialCurve(offset.rotation, t);
		if (angle > 0.0f)
		{
			const DirectX::XMVECTOR diffRot = DirectX::XMQuaternionRotationNormal(DirectX::XMLoadFloat3(&offset.rotationAxis), angle);
			DirectX::XMStoreFloat4(&skinned.localRotations[i],
				DirectX::XMQuaternionNormalize(
					DirectX::XMQuaternionMultiply(DirectX::XMLoadFloat4(&skinned.localRotations[i]), diffRot)));
		}
	}

	// 進み具合(Inspector で確かめる用)
	animator.blendRate = (animator.blendTime > 0.0f) ? (std::min)(1.0f, t / animator.blendTime) : 1.0f;
	if (t >= animator.blendTime)
	{
		animator.isBlending = false;
	}
}

// キーフレーム補間（位置）
DirectX::XMFLOAT3 AnimationSystem::InterpolatePosition(
	const std::vector<Model::VectorKeyframe>& keyframes,
	float time)
{
	if (keyframes.size() == 1)
	{
		return keyframes[0].value;
	}

	// 前後のキーフレームを探す
	for (int i = 0; i < (int)keyframes.size() - 1; i++)
	{
		if (time <= keyframes[i + 1].seconds)
		{
			float t = (time - keyframes[i].seconds) / (keyframes[i + 1].seconds - keyframes[i].seconds);

			DirectX::XMVECTOR a = DirectX::XMLoadFloat3(
				&keyframes[i].value);
			DirectX::XMVECTOR b = DirectX::XMLoadFloat3(
				&keyframes[i + 1].value);

			DirectX::XMFLOAT3 result;
			DirectX::XMStoreFloat3(
				&result,
				DirectX::XMVectorLerp(a, b, t));
			return result;
		}
	}
	// 末尾を返す
	return keyframes.back().value;
}

// キーフレーム補間（回転）
DirectX::XMFLOAT4 AnimationSystem::InterpolateRotation(
	const std::vector<Model::QuaternionKeyframe>& keyframes,
	float time)
{
	if (keyframes.size() == 1)
	{
		return keyframes[0].value;
	}

	for (int i = 0; i < (int)keyframes.size() - 1; i++)
	{
		if (time <= keyframes[i + 1].seconds)
		{
			float t = (time - keyframes[i].seconds) / (keyframes[i + 1].seconds - keyframes[i].seconds);

			DirectX::XMVECTOR a = DirectX::XMLoadFloat4(
				&keyframes[i].value);
			DirectX::XMVECTOR b = DirectX::XMLoadFloat4(
				&keyframes[i + 1].value);

			DirectX::XMFLOAT4 result;
			DirectX::XMStoreFloat4(
				&result,
				DirectX::XMQuaternionSlerp(a, b, t));
			return result;
		}
	}
	return keyframes.back().value;
}

// キーフレーム補間（スケール）
DirectX::XMFLOAT3 AnimationSystem::InterpolateScale(
	const std::vector<Model::VectorKeyframe>& keyframes,
	float time)
{
	if (keyframes.size() == 1)
	{
		return keyframes[0].value;
	}

	for (int i = 0; i < (int)keyframes.size() - 1; i++)
	{
		if (time <= keyframes[i + 1].seconds)
		{
			float t = (time - keyframes[i].seconds) / (keyframes[i + 1].seconds - keyframes[i].seconds);

			DirectX::XMVECTOR a = DirectX::XMLoadFloat3(
				&keyframes[i].value);
			DirectX::XMVECTOR b = DirectX::XMLoadFloat3(
				&keyframes[i + 1].value);

			DirectX::XMFLOAT3 result;
			DirectX::XMStoreFloat3(
				&result,
				DirectX::XMVectorLerp(a, b, t));
			return result;
		}
	}
	return keyframes.back().value;
}

// ノードのグローバル行列を再帰計算してボーン行列に書き込む
void AnimationSystem::CalcBoneTransforms(
	Model& model,
	const Model::Animation& animation,
	float time,
	std::vector<DirectX::XMFLOAT3>& outPositions,
	std::vector<DirectX::XMFLOAT4>& outRotations,
	std::vector<DirectX::XMFLOAT3>& outScales,
	int rootMotionNodeIndex) 
{
	auto& nodes = model.GetNodes();

	outPositions.resize(nodes.size());
	outRotations.resize(nodes.size());
	outScales.resize(nodes.size());

	for (int i = 0; i < (int)nodes.size(); i++)
	{
		outPositions[i] = nodes[i].position;
		outRotations[i] = nodes[i].rotation;
		outScales[i] = nodes[i].scale;

		// キーフレームがあれば補間して上書き
		if (i < (int)animation.nodeAnims.size())
		{
			const auto& nodeAnim = animation.nodeAnims[i];

			if (!nodeAnim.positionKeyframes.empty())
			{
				outPositions[i] = InterpolatePosition(nodeAnim.positionKeyframes, time);
			}
			if (!nodeAnim.rotationKeyframes.empty())
			{
				outRotations[i] = InterpolateRotation(nodeAnim.rotationKeyframes, time);
			}
			if (!nodeAnim.scaleKeyframes.empty())
			{
				outScales[i] = InterpolateScale(nodeAnim.scaleKeyframes, time);
			}
		}

		// ルートモーション対象ノードはバインドポーズの位置に固定する
		if (i == rootMotionNodeIndex)
		{
			outPositions[i] = nodes[i].position;
		}
	}
}

// 2つのポーズをrateで補間する
void AnimationSystem::BlendPoses(
	const std::vector<DirectX::XMFLOAT3>& posA,
	const std::vector<DirectX::XMFLOAT4>& rotA,
	const std::vector<DirectX::XMFLOAT3>& scaleA,
	const std::vector<DirectX::XMFLOAT3>& posB,
	const std::vector<DirectX::XMFLOAT4>& rotB,
	const std::vector<DirectX::XMFLOAT3>& scaleB,
	float rate,
	std::vector<DirectX::XMFLOAT3>& outPositions,
	std::vector<DirectX::XMFLOAT4>& outRotations,
	std::vector<DirectX::XMFLOAT3>& outScales)
{
	size_t count = posA.size();

	std::vector<DirectX::XMFLOAT3> tempPos(count);
	std::vector<DirectX::XMFLOAT4> tempRot(count);
	std::vector<DirectX::XMFLOAT3> tempScale(count);

	for (size_t i = 0; i < count; i++)
	{
		DirectX::XMStoreFloat3(&tempPos[i],
			DirectX::XMVectorLerp(DirectX::XMLoadFloat3(&posA[i]), DirectX::XMLoadFloat3(&posB[i]), rate));

		DirectX::XMStoreFloat4(&tempRot[i],
			DirectX::XMQuaternionSlerp(DirectX::XMLoadFloat4(&rotA[i]), DirectX::XMLoadFloat4(&rotB[i]), rate));

		DirectX::XMStoreFloat3(&tempScale[i],
			DirectX::XMVectorLerp(DirectX::XMLoadFloat3(&scaleA[i]), DirectX::XMLoadFloat3(&scaleB[i]), rate));
	}

	outPositions = std::move(tempPos);
	outRotations = std::move(tempRot);
	outScales = std::move(tempScale);
}

// 指定時刻のローカル位置を求める
DirectX::XMFLOAT3 AnimationSystem::CalcNodeLocalPosition(
	const Model::Animation& animation,
	int nodeIndex,
	const Model::Node& node,
	float time)
{
	// アニメーションが無ければバインドポーズの位置を返す
	if (nodeIndex >= (int)animation.nodeAnims.size())
	{
		return node.position;
	}

	const auto& nodeAnim = animation.nodeAnims[nodeIndex];
	if (nodeAnim.positionKeyframes.empty())
	{
		return node.position;
	}

	return InterpolatePosition(nodeAnim.positionKeyframes, time);
}

// ルートモーションの移動量を計算する
DirectX::XMFLOAT3 AnimationSystem::CalcRootMotionDelta(
	const Model& model,
	const Model::Animation& animation,
	int rootMotionNodeIndex,
	float oldTime,
	float newTime)
{
	const auto& node = model.GetNodes()[rootMotionNodeIndex];

	// ポーズ取得用のラムダ
	auto getPos = [&](float t)
		{
			return CalcNodeLocalPosition(animation, rootMotionNodeIndex, node, t);
		};

	DirectX::XMFLOAT3 delta{ 0.0f, 0.0f, 0.0f };

	if (oldTime > newTime)
	{
		// ループした：進む前からクリップの最後まで ＋ クリップの頭から進んだ後まで
		DirectX::XMFLOAT3 beginPos = getPos(0.0f);
		DirectX::XMFLOAT3 oldPos = getPos(oldTime);
		DirectX::XMFLOAT3 endPos = getPos(animation.secondsLength);
		DirectX::XMFLOAT3 newPos = getPos(newTime);

		delta.x = (endPos.x - oldPos.x) + (newPos.x - beginPos.x);
		delta.y = (endPos.y - oldPos.y) + (newPos.y - beginPos.y);
		delta.z = (endPos.z - oldPos.z) + (newPos.z - beginPos.z);
	}
	else
	{
		DirectX::XMFLOAT3 oldPos = getPos(oldTime);
		DirectX::XMFLOAT3 newPos = getPos(newTime);

		delta.x = newPos.x - oldPos.x;
		delta.y = newPos.y - oldPos.y;
		delta.z = newPos.z - oldPos.z;
	}

	return delta;
}
