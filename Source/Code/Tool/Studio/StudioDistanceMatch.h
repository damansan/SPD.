#pragma once
#include "IStudioAttachment.h"
#include "Engine/Core/JsonFileCache.h"
#include "Engine/Data/DistanceMatchData.h"
#include "Engine/Resource/Model.h"
#include <imgui.h>
#include <string>

struct AnimatorComponent;

class StudioDistanceMatch : public IStudioAttachment
{
public:
	StudioDistanceMatch() = default;
	~StudioDistanceMatch() = default;

	void SetWindowId(int id) { windowId = id; }

	// ImGui描画
	void DrawGUI(entt::registry& registry, StudioContext& context) override;

private:
	// == 内部状態 == //
	int windowId = 0;

	DistanceMatchData data;                      // 編集中の設定
	JsonFileCache<DistanceMatchData> fileCache;  // ファイルの読み書き
	std::string loadedModelPath;                 // 最後に読み込んだモデルパス
	bool isDirty = false;                        // 未保存の変更があるか

	float checkDistance = 0.3f;                  // 確認欄に入れた距離(Start:進んだ距離 / Stop:残り距離)

	// == 描画 == //
	void DrawGraph(const DistanceCurve& curve, float clipLength, float previewTime, float checkTime); // 距離カーブのグラフ
	void DrawDetailPanel(const std::string& clipName, const DistanceCurve& curve, float clipLength, float checkTime,
		AnimatorComponent& animator, StudioContext& context);                                         // 右側の詳細パネル
	void DrawRegisteredList();

	// == 計算 == //
	static float CalcCheckTime(const DistanceMatchClipSetting* setting, const DistanceCurve& curve, float distance); // 確認欄の距離から時刻を逆引きする

	void Load(const std::string& modelPath); // 読み込み
	void Save(const std::string& modelPath); // 保存
};