#pragma once
#pragma once
#include <DirectXMath.h>
#include "Engine/ECS/Reflect.h"

// キャラクターが触れた面の結果
struct CharacterContactComponent
{
	REFLECT_BEGIN(CharacterContactComponent, "Character Contact")

		REFLECT_FIELD(bool, hitSide, (false), ("横方向に当たった", 0.0f, 0.0f, 0.1f, "", FieldFlags::VisibleOnly | FieldFlags::Transient))  // このフレームの 移動 で横に当たったか
		REFLECT_FIELD(DirectX::XMFLOAT3, sideNormal, (0.0f, 0.0f, 0.0f), ("横方向の法線", 0.0f, 0.0f, 0.1f, "", FieldFlags::VisibleOnly | FieldFlags::Transient)) // 横に当たった面の法線
		REFLECT_FIELD(bool, canStand, (true), ("元の高さへ戻れるか", 0.0f, 0.0f, 0.1f, "", FieldFlags::VisibleOnly | FieldFlags::Transient)) // 元の高さに戻っても、何にも重ならないか

		REFLECT_FIELD(bool, hitGround, (false), ("地面へ当たった", 0.0f, 0.0f, 0.1f, "", FieldFlags::VisibleOnly | FieldFlags::Transient)) // このフレームの move で下に当たったか
		REFLECT_FIELD(DirectX::XMFLOAT3, groundNormal, (0.0f, 1.0f, 0.0f), ("下方向の法線", 0.0f, 0.0f, 0.1f, "", FieldFlags::VisibleOnly | FieldFlags::Transient)) // 下に当たった面の法線(当たっていなければ真上)

		REFLECT_END()
};