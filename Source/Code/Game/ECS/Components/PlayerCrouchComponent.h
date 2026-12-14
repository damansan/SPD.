#pragma once
#include "Engine/ECS/Reflect.h"

struct PlayerCrouchComponent
{
	REFLECT_BEGIN(PlayerCrouchComponent, "Player Crouch")

		REFLECT_FIELD(float, walkSpeed,      (1.2f), ("しゃがみの速度",      0.0f, 10.0f)) // しゃがみ歩きの速さ
		REFLECT_FIELD(float, accelHalfLife, (0.08f), ("加速時の半減期", 0.0f, 1.0f))  // 加速時の半減期
		REFLECT_FIELD(float, decelHalfLife, (0.08f), ("減速時の半減期", 0.0f, 1.0f))  // 減速時の半減期
		REFLECT_FIELD(float, turnSpeed,      (8.0f), ("旋回速度",      0.0f, 30.0f)) // 旋回速度
		REFLECT_FIELD(float, heightScale, (0.5f), ("しゃがみ中のあたり判定の高さ", 0.1f, 1.0f))        // しゃがみ中の当たり判定の高さ
		
		// 状態
		REFLECT_FIELD(bool, wantsStand, (false), ("立ちたい", 0.0f, 0.0f, 0.1f, "", FieldFlags::VisibleOnly | FieldFlags::Transient)) // 立ちたい
		REFLECT_FIELD(bool, standRequested, (false), ("立ちたいかつ立てる", 0.0f, 0.0f, 0.1f, "", FieldFlags::VisibleOnly | FieldFlags::Transient)) // 立ちたい かつ 立てる

		REFLECT_END()
};