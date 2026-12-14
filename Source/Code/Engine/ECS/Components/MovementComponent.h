#pragma once
#include <DirectXMath.h>
#include "Engine/ECS/Reflect.h"

struct MovementComponent
{
	REFLECT_BEGIN(MovementComponent, "Movement")

		// 設定値
		REFLECT_FIELD(float,             gravity,     (-20.0f),           ("重力",   -100.0f, 0.0f         ))  
		REFLECT_FIELD(DirectX::XMFLOAT3, velocity,    (0.0f, 0.0f, 0.0f), ("速度",   0.0f,   0.0f,  0.01f ))
		REFLECT_FIELD(bool,              isGrounded,  (false),            ("地面に立っている"                      ))
		REFLECT_FIELD(float,             planarSpeed, (0.0f),             ("平面速度", 0.0f, 0.0f, 0.01f, "", FieldFlags::VisibleOnly | FieldFlags::Transient))

		// 重力の倍率
		REFLECT_FIELD(float, gravityScale, (1.0f), ("重力倍率", 0.0f, 0.0f, 0.01f, "", FieldFlags::VisibleOnly | FieldFlags::Transient))
		// 当たり判定(高さ)の倍率
		REFLECT_FIELD(float, heightScale, (1.0f), ("あたり判定倍率(高さ)", 0.0f, 0.0f, 0.01f, "", FieldFlags::VisibleOnly | FieldFlags::Transient))
		// 当たり判定 (幅) の倍率
		REFLECT_FIELD(float, radiusOverride, (0.0f), ("あたり判定倍率(幅)", 0.0f, 0.0f, 0.01f, "", FieldFlags::VisibleOnly | FieldFlags::Transient))
	REFLECT_END()
};