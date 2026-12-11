#pragma once
#include <string>
#include <vector>
#include <json.hpp>

// どの距離で再生位置を決めるか
enum class DistanceMatchMode
{
	Start,	// 動き出してから進んだ距離
	Stop,	// 停止地点までの残り距離
};

// 1クリップ分の設定
struct DistanceMatchClipSetting
{
	std::string       clipName;
	DistanceMatchMode mode = DistanceMatchMode::Start;
};

// 1クリップ分の距離カーブ
struct DistanceCurve
{
	std::vector<float> times;      // キーフレームの時刻
	std::vector<float> distances;  // その時刻までの累計の道のり
	float totalDistance = 0.0f;    // 最後まで進んだときの距離
	float moveEndTime = 0.0f;    // 移動が終わった時刻

	// 距離が入っているか
	bool IsValid() const { return times.size() >= 2 && totalDistance > 0.0f; }

	// 頭から distance 進んだ時刻
	float TimeAtDistance(float distance) const;

	// 移動の終わりまで残り remaining の時刻
	float TimeAtRemainingDistance(float remaining) const;
};

// モデル1体分の設定をまとめたもの
class DistanceMatchData
{
public:
	std::vector<DistanceMatchClipSetting> clips;

	// 指定したクリップの設定を探す
	DistanceMatchClipSetting* Find(const std::string& clipName);
	const DistanceMatchClipSetting* Find(const std::string& clipName) const;

	nlohmann::ordered_json ToJson() const;
	void FromJson(const nlohmann::json& j);

	// モデルパスから保存先のパスを組み立てる
	static std::string GetFilePath(const std::string& modelPath);
};