cbuffer SpriteConstants : register(b0)
{
    float2 screenSize;
    float2 spritePosition;
    float2 spriteSize;
    float flipX;
    float rotation;    // 사각형 가운데를 축으로 돌리는 각도 (라디안, 화면에서 시계 방향이 +)
    float2 uvOffset;   // 텍스처에서 읽을 영역의 왼쪽 위 (0~1)
    float2 uvScale;    // 읽을 영역의 크기 (0~1). 시트의 한 프레임만 읽을 때 쓴다
    float4 fillColor;  // rgb: 덮어 칠할 색, a: 얼마나 덮을지 (0이면 원래 색, 1이면 단색 실루엣)
    float opacity;     // 전체 투명도 (1이면 그대로, 0이면 안 보임)
    float enemyRim;
    float cue, progress;
};

Texture2D spriteTexture : register(t0);
SamplerState pointSampler : register(s0);

struct VSOutput
{
    float4 position : SV_POSITION;
    float2 uv       : TEXCOORD0;
};

VSOutput VSMain(float2 position : POSITION)
{
    // 가운데를 (0, 0)으로 옮긴 뒤 회전하고 다시 제자리로 돌린다.
    // 화면 y가 아래로 커지므로, 이 식은 화면에서 시계 방향으로 돈다.
    float2 halfSize = spriteSize * 0.5f;
    float2 local = position * spriteSize - halfSize;
    float s = sin(rotation);
    float c = cos(rotation);
    float2 rotated = float2(local.x * c - local.y * s,
                            local.x * s + local.y * c);
    float2 pixel = spritePosition + halfSize + rotated;
    float2 ndc = float2(pixel.x / screenSize.x * 2.0f - 1.0f,
                        1.0f - pixel.y / screenSize.y * 2.0f);

    VSOutput output;
    output.position = float4(ndc, 0.0f, 1.0f);
    // 사각형 안에서의 위치(0~1). 뒤집기는 프레임 안에서만 일어나야 하므로 먼저 적용한다.
    float2 localUv = position;
    if (flipX > 0.5f)
    {
        localUv.x = 1.0f - localUv.x;
    }
    // 시트 전체 중 이번 프레임 영역으로 옮긴다.
    output.uv = uvOffset + localUv * uvScale;
    return output;
}

// SpriteTint::cue: local UVs keep each warning aligned with its mirrored pose.
float4 Warning(float2 uv)
{
    float2 p = uv * 2 - 1;
    float t = saturate(progress);
    float flash = smoothstep(.76, .96, t);
    float3 ink = float3(.065,.018,.092);
    float3 red = float3(1,.035,.105);
    float3 hot = float3(1,.91,.82);
    float4 result = 0;
    if (cue == 1) // Glint
    {
        float2 d = abs(p);
        float star = min(d.x * 12 + d.y, d.y * 10 + d.x);
        float core = 1 - smoothstep(.35,.92,length(p*float2(7,4)));
        float halo = exp(-length(p * float2(6,3)));
        result = float4(lerp(red,hot,core*flash),saturate(halo*2 + flash*(1-smoothstep(.5,1,star))));
    }
    else if (cue == 2) // Three curved claw tips
    {
        float x = p.x + .32*p.y*p.y - .13*p.y;
        float dist = min(abs(x),abs(abs(x)-.53));
        float w = saturate(1-abs(p.y))*(.13+.12*t);
        result = float4(lerp(red,hot,flash*saturate(1-dist*14)),
                      (.35+.65*t)*(1-smoothstep(w*.35,w+.05,dist)));
    }
    else if (cue == 3) // Aiming line
    {
        float dash = 1-step(.32+.68*smoothstep(.36,.78,t),frac(uv.x*spriteSize.x/13));
        float a = exp(-abs(p.y)*4)*(.72+flash);
        result = float4(lerp(red,hot,.5*flash*(1-smoothstep(0,.22,abs(p.y)))),saturate(a*dash));
    }
    else if (cue == 4) // Ink pool
    {
        float r = length(p);
        float angle = atan2(p.y, abs(p.x) < .0001 ? .0001 : p.x);
        float grain = sin(angle*17 + 7*r)*.014+sin(angle*35)*.009;
        float edge = abs(r-.94-grain);
        float charge = 1-smoothstep(t,t+.016,frac(angle/6.283185+.25));
        float rim = (1-smoothstep(.028,.09,edge))*charge;
        float vein = abs(sin(8*angle+sin(r*16+angle)*.65));
        float cracks = (1-smoothstep(.03,.16,vein))*smoothstep(.18,.52,r);
        float fill = (1-smoothstep(.88,.96,r))*(1-smoothstep(t-.04,t+.04,r));
        float intensity = max(rim,fill*(.23+.65*cracks));
        result = float4(lerp(lerp(ink,red,intensity),hot,flash*rim*.4),
                      max(.8*fill,1-smoothstep(.04,.09,edge)));
    }
    else if (cue == 6) // Moving chevrons point along the path of the attack.
    {
        float x = uv.x * spriteSize.x;
        float chevron = abs(frac((x + abs(p.y)*8)/22 - t*1.6)-.5);
        float mask = (1-smoothstep(.055,.14,chevron))*(1-smoothstep(.55,.98,abs(p.y)));
        float fade = smoothstep(0,.12,uv.x)*(1-smoothstep(.88,1,uv.x));
        result = float4(lerp(red,hot,flash*.58),fade*(.35+.65*t)*max(mask,.24*(1-abs(p.y))));
    }
    else if (cue == 7) // Ink gathering around a bright core
    {
        float r = length(p);
        float glow = 1-smoothstep(.05,.55+.4*t,r);
        float spark = 1-smoothstep(.04,.16,abs(r-.67+.32*t));
        result = float4(lerp(red,hot,flash*glow),saturate((.36+t)*glow+.46*spark));
    }
    else if (cue == 8) // Light travels from the hilt to the tip.
    {
        float edge = abs(p.y);
        float charge = 1-smoothstep(t,t+.18,uv.x);
        result = float4(lerp(red,hot,flash*(1-smoothstep(0,.36,edge))),
                        (.18+.82*charge)*(1-smoothstep(.12,.91,edge)));
    }
    else
    {
        // Brush crescent from the caster toward the outer limit of the sweep
        float u = saturate(uv.x);
        float curve = .42 + .32*sqrt(saturate(1-(2*u-1)*(2*u-1))) - .24*u*u;
        float w = .26*pow(max(.001,sin(u*3.14159)),.72)*(.45+u);
        float v = uv.y-curve;
        float grain = .016*sin(u*97)+.008*sin(u*177);
        float feather = 1-smoothstep(w*.75,w+.028,abs(v+grain));
        float rim = 1-smoothstep(.008,.045,abs(v-w*.76));
        float lit = smoothstep(.34,.94,t)*rim;
        result = float4(lerp(ink,red,lit),max(feather*(.62+.38*t),lit));
    }
    return result;
}

float4 PSMain(VSOutput input) : SV_TARGET
{
    if (cue == 10) // Nine independently animated foxfire tails
    {
        float2 p = floor(input.uv * spriteSize * .66) / (spriteSize * .66);
        float t = p.x;
        float y = p.y - .5 + .17 * sin(7*t + progress*.35) * t + .10*sin(5*t);
        float width = .04*(1-t) + .19*sin(3.14159*t);
        float edge = abs(y) / max(width,.001);
        float3 col = lerp(float3(.64,.32,.68), float3(1,.87,.98), step(edge,.78));
        if (y < -.02 && edge < .75) col = 1;
        if (t + .055*sin(y*52) > .72)
            col = lerp(float3(1,.69,.89), float3(1,.16,.58), saturate((t-.72)*4));
        if (edge > 1) col = float3(1,.17,.57);
        return float4(col, opacity * (edge <= 1 ? 1 : .36*saturate(2-edge)));
    }
    if (cue == 9) // TitleInk: only the two plumes above the roof move.
    {
        float2 p = input.uv * float2(1280,720);
        float2 a = (p - float2(715,199)) / float2(94,37);
        float2 b = (p - float2(804,165)) / float2(93,35);
        float mask = 1 - smoothstep(.48,1,min(length(a),length(b)));
        mask *= 1 - smoothstep(183,199,p.y) * smoothstep(778,834,p.x);
        float phase = progress * 6.2831853 + p.x * .036;
        float2 drift = float2(7*sin(phase+p.y*.04), 6*cos(phase)+2*sin(phase*2));
        return spriteTexture.SampleLevel(pointSampler, input.uv+mask*drift/float2(1280,720),0);
    }
    if (cue > 0)
        return Warning(input.uv);
    float4 color = spriteTexture.Sample(pointSampler, input.uv);
    if (enemyRim > 0)
    {
        // 화면 픽셀 단위 외곽선. 인접 애니메이션 칸을 읽지 않는다.
        float2 px = uvScale / spriteSize;
        float2 lo = uvOffset + px * .5;
        float2 hi = uvOffset + uvScale - px * .5;
        float2 dx = float2(px.x, 0), dy = float2(0, px.y);
        float edge = max(spriteTexture.SampleLevel(pointSampler, clamp(input.uv + dx, lo, hi), 0).a,
                         spriteTexture.SampleLevel(pointSampler, clamp(input.uv - dx, lo, hi), 0).a);
        edge = max(edge, spriteTexture.SampleLevel(pointSampler, clamp(input.uv + dy, lo, hi), 0).a);
        edge = max(edge, spriteTexture.SampleLevel(pointSampler, clamp(input.uv - dy, lo, hi), 0).a);
        float red = saturate((color.r - max(color.g, color.b) - .07) * 4);
        color.rgb += red * float3(.42, .045, .035);
        color.rgb = lerp(float3(.72, .55, .95), color.rgb, color.a);
        color.a = max(color.a, edge * enemyRim);
    }
    // 잔상처럼 그림 모양은 그대로 두고 색만 한 가지로 칠할 때 쓴다.
    color.rgb = lerp(color.rgb, fillColor.rgb, fillColor.a);
    color.a *= opacity;
    return color;
}
