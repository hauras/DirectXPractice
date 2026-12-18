#pragma once
#include <d3d11.h>
#include "Game/Kunai/Kunai.h"  // KunaiKind, KunaiResources
#include "Graphics/Texture.h"

class SpriteRenderer;

// 화면 왼쪽 아래의 쿠나이 고르기 표시. 칸마다 쿠나이 그림이 하나씩 있다 (1 기본, 2 폭화, 3 관통).
// 고른 칸은 밝고 매화 분홍 테두리, 안 고른 칸은 흐리다.
// 스태미나가 모자란 특수 쿠나이는 회색으로 칠해서 지금 던지면 기본 쿠나이가 나간다는 걸 보여 준다.
class KunaiSelector
{
public:
    bool Initialize(ID3D11Device* device);  // 사각형을 칠할 흰 그림을 불러온다

    // selected = 지금 고른 종류, stamina = 지금 스태미나 (칸마다 자기 비용과 비교한다)
    void Update(float deltaTime, KunaiKind selected, float stamina);

    // 화면 좌표로 그린다 (카메라·흔들림을 안 탄다). 쿠나이 그림은 쿠나이와 같은 것을 빌려 쓴다.
    void Draw(SpriteRenderer& spriteRenderer, const KunaiResources& kunaiResources, float screenHeight, bool awakened = false) const;

private:
    Texture whiteTexture;
    KunaiKind selected = KunaiKind::Normal;
    float stamina = 0.0f;
    float popTime = 0.0f;  // 고른 칸이 바뀐 순간 톡 커졌다가 돌아오는 남은 시간
};
