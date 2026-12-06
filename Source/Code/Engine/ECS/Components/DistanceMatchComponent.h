#pragma once
#include <DirectXMath.h>
#include "Engine/ECS/Reflect.h"

// 距離合わせを使うエンティティに付ける
struct DistanceMatchComponent
{
	REFLECT_BEGIN(DistanceMatchComponent, "Distance Match")

		REFLECT_FIELD(bool, enabled, (true), ("Enabled")) // 使うか
		REFLECT_FIELD(bool, active, (false), ("Active", 0.0f, 0.0f, 0.1f, "", FieldFlags::VisibleOnly | FieldFlags::Transient)) // 今のクリップで距離合わせをしているか
		REFLECT_FIELD(float, traveledDistance, (0.0f), ("Traveled", 0.0f, 0.0f, 0.1f, "", FieldFlags::VisibleOnly | FieldFlags::Transient)) // クリップが始まってから進んだ距離
		REFLECT_FIELD(float, matchedTime, (0.0f), ("Matched Time", 0.0f, 0.0f, 0.1f, "", FieldFlags::VisibleOnly | FieldFlags::Transient)) // 距離から逆引きした時刻

		REFLECT_END()

		// 前のフレームの位置
		DirectX::XMFLOAT3 lastPosition{ 0.0f, 0.0f, 0.0f };
	bool hasLastPosition{ false }; // lastPosition が入っているか
};