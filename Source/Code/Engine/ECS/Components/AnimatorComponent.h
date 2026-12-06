#pragma once
#include <string>
#include <vector>
#include <DirectXMath.h>
#include "Engine/ECS/Reflect.h"

// 差が0へ減っていく曲線
struct InertialCurve
{
    float x0 = 0.0f;       // 始まりの差
    float v0 = 0.0f;       // 始まりの差の速さ
    float a0 = 0.0f;       // 始まりの差の加速度
    float A = 0.0f;        // 5次の係数
    float B = 0.0f;        // 4次の係数
    float C = 0.0f;        // 3次の係数
    float duration = 0.0f; // 0になるまでの秒数
};

// 1本のボーンの差
struct InertialBoneOffset
{
    DirectX::XMFLOAT3 positionDir{ 0.0f, 0.0f, 0.0f };  // 位置の差の向き
    InertialCurve     position;                         // 位置の差の長さ
    DirectX::XMFLOAT3 rotationAxis{ 0.0f, 1.0f, 0.0f }; // 回転の差の軸
    InertialCurve     rotation;                         // 回転の差の角度
};


struct AnimatorComponent
{
    REFLECT_BEGIN(AnimatorComponent,"Animator")

        // 再生関連
        REFLECT_FIELD(float, playSpeed, (1.0f),  ("Play Speed", 0.0f, 3.0f))                 // 再生速度
        REFLECT_FIELD(bool,  loop,      (true),  ("Loop"))                                   // ループフラグ
        REFLECT_FIELD(bool,  isEnd,     (false), ("Is End",     0.0f, 0.0f, 0.1f, "", FieldFlags::VisibleOnly | FieldFlags::Transient)) // 再生終了フラグ
        
        REFLECT_FIELD(float, normalizedTime, (0.0f), ("Normalized Time", 0.0f, 1.0f, 0.1f, "", FieldFlags::VisibleOnly | FieldFlags::Transient)) // 今のクリップがどこまで進んだか
        
        // ブレンド関連
        REFLECT_FIELD(float, blendRate, (0.0f),  ("Blend Rate",  0.0f, 1.0f, 0.1f, "", FieldFlags::VisibleOnly | FieldFlags::Transient)) // ブレンドの進み具合
        REFLECT_FIELD(bool, isBlending, (false), ("Is Blending", 0.0f, 0.0f, 0.1f, "", FieldFlags::VisibleOnly | FieldFlags::Transient)) // ブレンド中か

        // ルートモーション関連
        REFLECT_FIELD(bool, useRootMotionY,            (false), ("Use Root Motion Y")) // Y軸適応
        REFLECT_FIELD(bool, useRootMotion,             (false), ("Use Root Motion"))   // ルートモーション使用
        REFLECT_FIELD(std::string, activeRootMotionNode, (""), ("Active Root Node", 0.0f, 0.0f, 0.1f, "", FieldFlags::VisibleOnly | FieldFlags::Transient)) // 実際に使っているルートノード名
    
        REFLECT_END()


    // 再生関連
    std::string currentAnimation;      // 現在のアニメーション名
    float       animationTime{ 0.0f }; // 現在の再生時間
    bool        isPlaying{ true };     // 再生中フラグ
    bool        usePreview{ false };   // プレビュー用のクリップで再生する

    // 直前の Update で再生した区間
    float stepFromTime{ 0.0f };  // 進む前の時刻
    float stepToTime{ 0.0f };    // 進んだ後の時刻
    bool  stepWrapped{ false };  // ループで頭に戻ったか
    bool  clipStarted{ true };   // クリップを頭から再生し始めたばかりか
    
    // ブレンド関連
    float blendTime{ 0.0f };              // 差を0にするまでの秒数
    bool  blendSnapshotPending{ false };  // 次の更新で、直前に出したポーズとの差を求めるか
    float blendElapsed{ 0.0f };           // 差を求めてからの経過時間

    // ボーンごとの差
    std::vector<InertialBoneOffset> inertialOffsets;

    // AnimationSystem が直前に出したポーズ
    std::vector<DirectX::XMFLOAT3> lastPosePositions; // 1フレーム前
    std::vector<DirectX::XMFLOAT4> lastPoseRotations;
    std::vector<DirectX::XMFLOAT3> prevPosePositions; // 2フレーム前
    std::vector<DirectX::XMFLOAT4> prevPoseRotations;
    float lastElapsedTime{ 0.0f };                    // 1フレーム前の経過時間
    
    // ルートモーション関連
    DirectX::XMFLOAT3 rootMotionDelta{ 0.0f, 0.0f, 0.0f }; // ルートモーション移動量

    // アニメーショングラフ
	int currentParentStateId{ -1 }; // 現在の親ステートID
	int currentChildStateId{ -1 };  // 現在の子ステートID

    // 速度カーブ
    float speedCurveMultiplier{ 1.0f };

    // 再生位置の指定
    bool  hasTimeOverride{ false }; // 今回は時間を進めず、timeOverride の時刻にするか
    float timeOverride{ 0.0f };     // その時刻
};