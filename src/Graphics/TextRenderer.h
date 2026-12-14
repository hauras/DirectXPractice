#pragma once
#include "Graphics/Texture.h"
#include <vector>

class SpriteRenderer;

// 한 줄을 한 번만 그려 두고, 필요한 글자 수만큼 잘라서 출력한다.
class TextRenderer
{
public:
    bool Prepare(ID3D11Device* device, const std::wstring& text);
    void Draw(SpriteRenderer& renderer, float x, float y, float scale,
              std::size_t visible, float opacity) const;
    float Width() const { return static_cast<float>(texture.GetWidth()); }
    static constexpr int Height = 44;

private:
    Texture texture;
    std::vector<int> advances;
};
