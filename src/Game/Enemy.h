#pragma once
#include <d3d11.h>
#include "Core/Audio.h"
#include "Game/CharacterBase.h"
#include "Graphics/SpriteAnimation.h"
#include "Graphics/Texture.h"

class SpriteRenderer;

// 먹물 그림자 요괴(졸개). 발판 위를 좌우로 순찰한다.
// 벽에 막히거나 발 앞이 낭떠러지면 뒤돈다.
class Enemy : public CharacterBase
{
public:
    // 요괴는 처음에 왼쪽(주인공 쪽)을 본다. 몸통은 주인공보다 조금 작다.
    Enemy()
    {
        facingLeft = true;
        bodyHalfWidth = 18.0f;
        bodyHeight = 88.0f;
    }

    // 그림과 맞는 소리를 불러온다. 실패하면 false. audio는 가리키기만 한다.
    bool Initialize(ID3D11Device* device, Audio& audio);
    void Update(float deltaTime);
    void Draw(SpriteRenderer& spriteRenderer) const;

    void AddMark();  // 매화 표식 하나 쌓기 (최대 3). 쿠나이가 박힐 때 부른다
    int GetMarkCount() const {return markCount;}

    // 사각형(left~right, top~bottom)이 몸 상자와 겹치면 true. 칼 상자 판정에 쓴다.
    bool Overlaps(float left, float top, float right, float bottom) const;
    // 다른 몸(주인공) 상자와 겹쳤으면, 그 상자 밖으로 옆으로 밀려난다.
    // 적이 주인공을 뚫고 지나가거나, 베면서 미끄러지는 주인공이 적을 뚫고 지나가지 않게 한다.
    void PushOutOf(float left, float top, float right, float bottom);
    // 칼에 맞았다. hit = 몇 타인지 (0, 1, 2). attackerX = 때린 쪽 발 x (그 반대쪽으로 밀려난다)
    // 흰색으로 번쩍이고, 피격음을 내고, 잠깐 멈칫하며 밀려난다. 3타는 크게 밀린다.
    // 평타(1·2·3타 아무거나)에 맞으면 쌓인 매화 표식이 터진다. 터진 표식 수(0~3)를 돌려준다.
    // 터지는 빛(PlumBurst)·멈칫·흔들림은 main이 이 수를 보고 건다.
    int TakeHit(int hit, float attackerX);

private:
    void UpdateMarks(float deltaTime);  // 표식 남은 시간 줄이기, 맥박 시계 돌리기

    Texture walkTexture;
    SpriteAnimation walkAnimation{4, 0.15f};  // 주인공 달리기(0.08)보다 느릿하게

    Texture markTexture;
    int markCount = 0; // 표식 수
    float markTime = 0.0f;  // 표식이 사라지기까지 남은 시간 (초)
    float markPulseTime = 0.0f;  // 표식 3개가 찬 뒤 흐른 시간. 진분홍 맥박에 쓴다

    // 맞았을 때
    Audio* audio = nullptr;
    Audio::SoundId hitSounds[3] = {Audio::InvalidSound, Audio::InvalidSound, Audio::InvalidSound};
    int nextHitSound = 0;           // 맞을 때마다 1 → 2 → 3 차례로 바꿔 튼다
    float flashTime = 0.0f;         // 흰색 번쩍임이 남은 시간
    float staggerTime = 0.0f;       // 멈칫(걷지 못함)이 남은 시간
    float knockbackSpeed = 0.0f;    // 밀려나는 속도 (픽셀/초, +면 오른쪽). 점점 줄어 0이 된다
};