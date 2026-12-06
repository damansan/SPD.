#include "StudioDistanceMatch.h"
#include "Engine/ECS/Components/SkinnedMeshComponent.h"
#include "Engine/ECS/Components/AnimatorComponent.h"
#include "Engine/Resource/DistanceCurveBuilder.h"

#include <algorithm>
#include <vector>
#include <cstdio>

namespace
{
	// 指定時刻までに進んだ距離
	float DistanceAtTime(const DistanceCurve& curve, float time)
	{
		if (!curve.IsValid()) return 0.0f;
		if (time <= curve.times.front()) return 0.0f;
		if (time >= curve.times.back())  return curve.totalDistance;

		for (size_t i = 1; i < curve.times.size(); ++i)
		{
			if (time <= curve.times[i])
			{
				const float t0 = curve.times[i - 1];
				const float t1 = curve.times[i];
				const float rate = (t1 > t0) ? (time - t0) / (t1 - t0) : 0.0f;
				return curve.distances[i - 1] + (curve.distances[i] - curve.distances[i - 1]) * rate;
			}
		}
		return curve.totalDistance;
	}

	// 目盛りの間隔
	float CalcGridStep(float range)
	{
		if (range <= 1.0f) return 0.25f;
		if (range <= 3.0f) return 0.5f;
		if (range <= 8.0f) return 1.0f;
		return 2.0f;
	}

	// モードの表示名
	const char* ModeName(DistanceMatchMode mode)
	{
		return (mode == DistanceMatchMode::Stop) ? "Stop" : "Start";
	}
}

// ImGui描画
void StudioDistanceMatch::DrawGUI(entt::registry& registry, StudioContext& context)
{
	if (!context.showDistanceMatch) return;

	std::string panelName = "Distance Match##" + std::to_string(windowId);
	ImGui::Begin(panelName.c_str());

	auto view = registry.view<SkinnedMeshComponent, AnimatorComponent>();
	if (view.begin() == view.end())
	{
		ImGui::Text("No skinned model.");
		ImGui::End();
		return;
	}

	auto entity = *view.begin();
	auto& skinned = view.get<SkinnedMeshComponent>(entity);
	auto& animator = view.get<AnimatorComponent>(entity);

	if (!skinned.model)
	{
		ImGui::End();
		return;
	}

	// モデルが切り替わったら読み込み直す
	if (loadedModelPath != context.currentModelPath)
	{
		Load(context.currentModelPath);
	}

	if (animator.currentAnimation.empty())
	{
		ImGui::TextDisabled("Select an animation from the Animator panel.");
		ImGui::End();
		return;
	}

	// 名前はコピーしておく
	const std::string clipName = animator.currentAnimation;

	// 再生に使っているクリップを探す
	const Model::Animation* animation = nullptr;
	for (const auto& anim : skinned.model->GetPlaybackAnimations(animator.usePreview))
	{
		if (anim.name == clipName) { animation = &anim; break; }
	}

	if (!animation)
	{
		ImGui::TextDisabled("Clip not found: %s", clipName.c_str());
		ImGui::End();
		return;
	}

	// カーブは毎フレーム作り直す
	const DistanceCurve curve = DistanceCurveBuilder::Build(*animation, skinned.model->GetRootNodeIndex());
	const float clipLength = animation->secondsLength;

	// 確認欄の時刻は、グラフと詳細パネルの両方で使うので1回だけ求める
	const float checkTime = CalcCheckTime(data.Find(clipName), curve, checkDistance);

	const float detailPanelWidth = 220.0f;

	// 左:グラフと一覧
	ImGui::BeginChild("DistanceMatchGraphArea", ImVec2(-detailPanelWidth, 0.0f));
	ImGui::TextDisabled("Clip: %s", clipName.c_str());
	ImGui::Separator();
	DrawGraph(curve, clipLength, animator.animationTime, checkTime);
	ImGui::Separator();
	DrawRegisteredList();
	ImGui::EndChild();

	ImGui::SameLine();

	// 右:詳細パネル
	ImGui::BeginChild("DistanceMatchDetail", ImVec2(detailPanelWidth, 0.0f), true);
	DrawDetailPanel(clipName, curve, clipLength, checkTime, animator, context);
	ImGui::EndChild();

	ImGui::End();
}

// 確認欄の距離から時刻を逆引きする
float StudioDistanceMatch::CalcCheckTime(const DistanceMatchClipSetting* setting, const DistanceCurve& curve, float distance)
{
	if (!curve.IsValid()) return -1.0f;

	// 未登録のクリップは Start として見る
	const bool isStop = (setting && setting->mode == DistanceMatchMode::Stop);
	return isStop ? curve.TimeAtRemainingDistance(distance) : curve.TimeAtDistance(distance);
}

// 読み込み
void StudioDistanceMatch::Load(const std::string& modelPath)
{
	// 無い・壊れているときは初期値が返る。無くて普通のファイルなので、ログは出さない
	data = fileCache.GetOrLoad(DistanceMatchData::GetFilePath(modelPath),
		[](DistanceMatchData& d, const nlohmann::json& j) { d.FromJson(j); }, JsonMissingLog::Silent);

	loadedModelPath = modelPath;
	isDirty = false;
}

// 保存
void StudioDistanceMatch::Save(const std::string& modelPath)
{
	if (modelPath.empty()) return;

	if (fileCache.Save(DistanceMatchData::GetFilePath(modelPath), data,
		[](const DistanceMatchData& d) { return d.ToJson(); }))
	{
		isDirty = false;
	}
}

// 距離カーブのグラフ
void StudioDistanceMatch::DrawGraph(const DistanceCurve& curve, float clipLength, float previewTime, float checkTime)
{
	ImGui::Text("Distance Curve");

	if (!curve.IsValid() || clipLength <= 0.0001f)
	{
		ImGui::TextDisabled("No root movement in this clip.");
		return;
	}

	// 描く範囲
	const ImVec2 graphMin = ImGui::GetCursorScreenPos();
	const float graphWidth = ImGui::GetContentRegionAvail().x;
	const float graphHeight = 220.0f;

	// パネルが狭すぎると InvisibleButton がサイズ0で止まるので、描かない
	if (graphWidth < 10.0f) return;

	const ImVec2 graphMax(graphMin.x + graphWidth, graphMin.y + graphHeight);

	// 上に1割の余白を取る
	const float distanceMax = curve.totalDistance * 1.1f;

	auto timeToX = [&](float time)
		{
			return graphMin.x + std::clamp(time / clipLength, 0.0f, 1.0f) * graphWidth;
		};
	auto distanceToY = [&](float distance)
		{
			return graphMax.y - std::clamp(distance / distanceMax, 0.0f, 1.0f) * graphHeight; // 上に行くほど遠い
		};

	ImDrawList* dl = ImGui::GetWindowDrawList();
	dl->AddRectFilled(graphMin, graphMax, IM_COL32(30, 30, 30, 255));

	// 移動の終わりより後を薄く塗る
	const float moveEndX = timeToX(curve.moveEndTime);
	dl->AddRectFilled(ImVec2(moveEndX, graphMin.y), graphMax, IM_COL32(60, 55, 30, 120));

	// 横の目盛り
	const float distanceStep = CalcGridStep(distanceMax);
	for (float d = 0.0f; d <= distanceMax; d += distanceStep)
	{
		const float y = distanceToY(d);
		dl->AddLine(ImVec2(graphMin.x, y), ImVec2(graphMax.x, y), IM_COL32(60, 60, 60, 150));

		char label[16];
		snprintf(label, sizeof(label), "%.2fm", d);
		dl->AddText(ImVec2(graphMin.x + 4.0f, y - 14.0f), IM_COL32(160, 160, 160, 255), label);
	}

	// 縦の目盛り
	const float timeStep = CalcGridStep(clipLength);
	for (float t = timeStep; t < clipLength; t += timeStep)
	{
		const float x = timeToX(t);
		dl->AddLine(ImVec2(x, graphMin.y), ImVec2(x, graphMax.y), IM_COL32(50, 50, 50, 150));

		char label[16];
		snprintf(label, sizeof(label), "%.2fs", t);
		dl->AddText(ImVec2(x + 2.0f, graphMax.y - 14.0f), IM_COL32(130, 130, 130, 255), label);
	}

	// カーブ本体
	std::vector<ImVec2> points;
	points.reserve(curve.times.size());
	for (size_t i = 0; i < curve.times.size(); ++i)
	{
		points.emplace_back(timeToX(curve.times[i]), distanceToY(curve.distances[i]));
	}
	dl->AddPolyline(points.data(), (int)points.size(), IM_COL32(120, 170, 255, 255), 0, 2.0f);

	// 移動の終わり
	dl->AddLine(ImVec2(moveEndX, graphMin.y), ImVec2(moveEndX, graphMax.y), IM_COL32(230, 200, 60, 220), 1.5f);

	// 再生位置
	const float playheadX = timeToX(previewTime);
	dl->AddLine(ImVec2(playheadX, graphMin.y), ImVec2(playheadX, graphMax.y), IM_COL32(220, 60, 60, 220), 1.5f);

	// 確認欄の点
	if (checkTime >= 0.0f)
	{
		const ImVec2 p(timeToX(checkTime), distanceToY(DistanceAtTime(curve, checkTime)));
		dl->AddCircleFilled(p, 5.0f, IM_COL32(80, 220, 120, 255));
	}

	// グラフ全体の当たり判定
	ImGui::InvisibleButton("DistanceGraph", ImVec2(graphWidth, graphHeight));
	if (ImGui::IsItemHovered())
	{
		const float rate = std::clamp((ImGui::GetMousePos().x - graphMin.x) / graphWidth, 0.0f, 1.0f);
		const float time = rate * clipLength;
		ImGui::SetTooltip("%.3f s / %.3f m", time, DistanceAtTime(curve, time));
	}
}

// 右側の詳細パネル
void StudioDistanceMatch::DrawDetailPanel(const std::string& clipName, const DistanceCurve& curve, float clipLength, float checkTime,
	AnimatorComponent& animator, StudioContext& context)
{
	// 保存
	if (ImGui::Button(isDirty ? "Save *###Save" : "Save###Save", ImVec2(-1.0f, 0.0f)))
	{
		Save(context.currentModelPath);
	}

	ImGui::Separator();

	// ---- 登録 ----
	DistanceMatchClipSetting* setting = data.Find(clipName);
	const bool hasDistance = curve.IsValid();

	// 距離が無いクリップは新しく登録できない
	bool use = (setting != nullptr);
	ImGui::BeginDisabled(!hasDistance && !use);
	if (ImGui::Checkbox("Use", &use))
	{
		if (use)
		{
			DistanceMatchClipSetting newSetting;
			newSetting.clipName = clipName;
			data.clips.push_back(newSetting);
		}
		else
		{
			data.clips.erase(
				std::remove_if(data.clips.begin(), data.clips.end(),
					[&](const DistanceMatchClipSetting& c) { return c.clipName == clipName; }),
				data.clips.end());
		}
		isDirty = true;

		// 追加・削除で配列が動くので、指していた先を探し直す
		setting = data.Find(clipName);
	}
	ImGui::EndDisabled();

	if (!hasDistance)
	{
		ImGui::TextDisabled("No root movement.");
	}

	// モード
	if (setting)
	{
		int mode = (setting->mode == DistanceMatchMode::Stop) ? 1 : 0;
		const char* modeNames[] = { "Start", "Stop" };
		if (ImGui::Combo("Mode", &mode, modeNames, IM_ARRAYSIZE(modeNames)))
		{
			setting->mode = (mode == 1) ? DistanceMatchMode::Stop : DistanceMatchMode::Start;
			isDirty = true;
		}
	}

	ImGui::Separator();

	// ---- 情報 ----
	ImGui::Text("Total    %.3f m", curve.totalDistance);
	ImGui::Text("MoveEnd  %.3f s", curve.moveEndTime);
	ImGui::Text("Length   %.3f s", clipLength);

	ImGui::Separator();

	// ---- 確認 ----
	if (!hasDistance) return;

	const bool isStop = (setting && setting->mode == DistanceMatchMode::Stop);
	ImGui::Text(isStop ? "Check: Remaining" : "Check: Traveled");

	ImGui::SetNextItemWidth(-1.0f);
	ImGui::DragFloat("##CheckDistance", &checkDistance, 0.01f, 0.0f, curve.totalDistance, "%.3f m");

	ImGui::Text("-> %.3f s", checkTime);

	// その時刻のポーズを見る(Animator のスライダーと同じ手順)
	if (ImGui::Button("Go to Pose", ImVec2(-1.0f, 0.0f)))
	{
		animator.animationTime = checkTime;
		animator.isPlaying = false;
		animator.isEnd = false;
		context.requestPoseUpdate = true;
	}
}

// 登録済みクリップの一覧
void StudioDistanceMatch::DrawRegisteredList()
{
	ImGui::Text("Registered (%d)", (int)data.clips.size());

	if (data.clips.empty())
	{
		ImGui::TextDisabled("None.");
		return;
	}

	for (const auto& clip : data.clips)
	{
		ImGui::BulletText("%s  [%s]", clip.clipName.c_str(), ModeName(clip.mode));
	}
}