#include "DistanceMatchData.h"
#include "Engine/Data/DataFileKind.h"
#include <algorithm> 

namespace
{
	// モードを文字列に
	const char* ModeToString(DistanceMatchMode mode)
	{
		switch (mode)
		{
		case DistanceMatchMode::Stop: return "Stop";
		default:                      return "Start";
		}
	}

	// 文字列をモードに
	DistanceMatchMode ModeFromString(const std::string& s)
	{
		if (s == "Stop") return DistanceMatchMode::Stop;
		return DistanceMatchMode::Start;
	}
}

// 指定したクリップの設定を探す
DistanceMatchClipSetting* DistanceMatchData::Find(const std::string& clipName)
{
	for (auto& clip : clips)
	{
		if (clip.clipName == clipName) return &clip;
	}
	return nullptr;
}
const DistanceMatchClipSetting* DistanceMatchData::Find(const std::string& clipName) const
{
	for (const auto& clip : clips)
	{
		if (clip.clipName == clipName) return &clip;
	}
	return nullptr;
}

// 保存
nlohmann::ordered_json DistanceMatchData::ToJson() const
{
	nlohmann::ordered_json j;
	j["clips"] = nlohmann::json::array();

	for (const auto& clip : clips)
	{
		nlohmann::ordered_json jc;
		jc["clipName"] = clip.clipName;
		jc["mode"] = ModeToString(clip.mode);
		j["clips"].push_back(jc);
	}

	return j;
}

// 読み込み
void DistanceMatchData::FromJson(const nlohmann::json& j)
{
	clips.clear();

	if (!j.contains("clips")) return;

	for (const auto& jc : j["clips"])
	{
		DistanceMatchClipSetting clip;
		clip.clipName = jc.value("clipName", "");
		clip.mode = ModeFromString(jc.value("mode", "Start"));
		clips.push_back(clip);
	}
}

// 頭から distance 進んだ時刻
float DistanceCurve::TimeAtDistance(float distance) const
{
	if (!IsValid()) return 0.0f;

	// 範囲外は端に寄せる
	if (distance <= 0.0f)          return times.front();
	if (distance >= totalDistance) return moveEndTime;

	// distance 以上になる最初のキーを探す
	const auto it = std::lower_bound(distances.begin(), distances.end(), distance);
	const size_t i = (size_t)(it - distances.begin());

	// 1つ前のキーとの間で線形補間する
	const float d0 = distances[i - 1];
	const float d1 = distances[i];
	const float rate = (distance - d0) / (d1 - d0);
	const float time = times[i - 1] + (times[i] - times[i - 1]) * rate;

	// 移動の終わりより後には行かない
	return (std::min)(time, moveEndTime);

}

// 移動の終わりまで残り remaining の時刻
float DistanceCurve::TimeAtRemainingDistance(float remaining) const
{
	return TimeAtDistance(totalDistance - remaining);
}

// モデルパスから保存先のパスを組み立てる
std::string DistanceMatchData::GetFilePath(const std::string& modelPath)
{
	return GetModelDataFilePath(modelPath, DataFileKind::DistanceMatch);
}