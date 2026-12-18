#pragma once
#include <d3d11.h>
#include "Graphics/Texture.h"

class SpriteRenderer;

// 스태미나(매화 기력) 값과 화면 왼쪽 위의 게이지.
// 가만히 있으면 차지 않고, 잘 싸워야 찬다 (평타 적중, 표식 터뜨리기, 완벽 회피).
// 특수 쿠나이에만 쓴다 (이동·회피·평타·기본 쿠나이·돌진에는 안 씀). 쓸 때는 TrySpend를 부른다.
class StaminaBar
{
public:
    static constexpr float MaxValue = 100.0f;

    bool Initialize(ID3D11Device* device);  // 틀 그림과 채우기용 흰 그림을 불러온다
    void Update(float deltaTime);
    // 화면 좌표로 그린다 (카메라·흔들림을 안 탄다). 부르기 전에 카메라 오프셋을 0으로 둔다.
    void Draw(SpriteRenderer& spriteRenderer) const;

    void Add(float amount);           // 채운다 (최대 MaxValue)
    bool TrySpend(float amount);      // 모자라면 false, 충분하면 빼고 true
    float GetValue() const { return value; }
    void Reset() { value = shownValue = drainDelay = gainFlashTime = fullPulseTime = 0; }

private:
    Texture frameTexture;  // stamina_bar_frame.png (500x50, 가운데 빈 칸에 게이지를 채운다)
    Texture whiteTexture;  // 색을 칠해서 사각형을 그리는 데 쓴다

    float value = 0.0f;           // 처음엔 비어 있고 싸우면서 찬다
    float shownValue = 0.0f;      // 줄어든 직후 잠깐 남겨 보여 주는 값 (얼마나 썼는지 보이게)
    float drainDelay = 0.0f;      // 이 시간이 지나야 shownValue가 따라 내려간다
    float gainFlashTime = 0.0f;   // 채워진 순간 게이지가 밝게 번쩍이는 남은 시간
    float fullPulseTime = 0.0f;   // 가득 찬 뒤 흐른 시간 (맥박)
};
