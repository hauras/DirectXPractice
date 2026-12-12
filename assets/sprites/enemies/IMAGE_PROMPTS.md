# 적 그림 프롬프트 (꼭 필요한 것만)

2026-12-11 정리. 이미 있는 그림과 함께 써야 하는 것만 적었다.
까마귀·방패 무사는 더 필요한 그림이 없다.

## 공통 규칙

- 배경 투명, 칸은 가로 한 줄.
- **캐릭터 시트**는 칸 아래에서 16px 위(192칸이면 y 176)에 발바닥을 두고 가로 가운데에 세운다. 이미 있는 시트와 같은 방향을 본다.
  - 투척병·제자·호랑이·화공: 왼쪽
  - 졸개: 오른쪽
- **효과·탄**은 칸 크기가 자유다. 각 프롬프트에 적힌 기준점에 맞춘다.
- 다 만든 뒤 말해 주면 발 위치를 맞추고 가장자리 얼룩을 지운다.

모든 프롬프트 끝에 붙이는 공통 문장:

```
Style: same as the existing ink yokai enemies of this game — pixel art, near-black purple ink bodies, dark violet shading, small lavender highlights, glowing red eyes, dripping ink droplets. Crisp pixels, transparent background, no text, no frame borders, no drop shadow.
```

---

## 1. 먹물 투척병

### 1-1. 먹물 덩어리 (날아가는 탄)
- 파일 `ink_spitter_blob.png`, 256×64 (64칸 × 4)
- 투척병이 손에 든 보라색 구슬과 같은 것이다.

```
Pixel art sprite sheet, 4 frames in one horizontal row, each cell 64x64, total 256x64.
A thrown glossy ball of dark purple-black ink, about 28px wide, the same ink orb the enemy holds in its hand, with a short tail of ink droplets trailing to the right (it flies to the left).
Frames: the ball wobbles and spins slightly, the droplet tail flickers. Ball centered in every cell.
```

### 1-2. 먹물 튀김 (맞으면 터짐)
- 파일 `ink_spitter_splash.png`, 512×128 (128칸 × 4)
- 기준점: 칸 가운데 아래, y 112 = 부딪힌 곳(바닥)

```
Pixel art sprite sheet, 4 frames in one horizontal row, each cell 128x128, total 512x128.
An ink ball splashing on impact. Impact point at the bottom center of the cell (x=64, y=112).
Frame 1: the ball squashes flat. Frame 2: ink bursts upward and outward in a splash crown with flying droplets. Frame 3: droplets spread wider, the splash thins. Frame 4: only a small flat ink puddle and a few fading droplets remain.
```

---

## 2. 먹 제자

### 2-1. 졸개가 먹물 웅덩이에서 솟아오르기
- 파일 `enemy_grunt_rise.png`, 768×192 (192칸 × 4)
- 졸개 시트와 똑같이 **오른쪽**을 보고, 발 y 176.
- 제자의 불러내기 시트 3·4칸에 나오는 보라색 웅덩이에서 생겨난다.

```
Pixel art sprite sheet, 4 frames in one horizontal row, each cell 192x192, total 768x192.
A shadow ink yokai (hunched black-purple humanoid with spiky ink hair, long claws, glowing red eyes, facing RIGHT) rising out of a glowing violet ink puddle on the ground.
The puddle is a flat glowing purple ellipse about 110px wide, centered at x=96, its surface at y=176.
Frame 1: only the puddle, bubbling, with a dark lump starting to bulge up. Frame 2: the head and shoulders emerge, ink streaming down. Frame 3: the body is out to the knees, arms dripping. Frame 4: fully standing on the puddle (feet at y=176), the puddle shrinking and fading.
The final frame must match the standing pose of the existing grunt walk sprite.
```

---

## 3. 먹 호랑이 (중간 보스)

### 3-1. 포효 (등장할 때와 체력 절반일 때)
- 파일 `ink_tiger_roar.png`, 1024×256 (256칸 × 4)
- **왼쪽**을 보고, 발 y 240.

```
Pixel art sprite sheet, 4 frames in one horizontal row, each cell 256x256, total 1024x256.
A huge ink tiger yokai (black-purple striped body, lavender cloud-swirl markings on the shoulder and hip, curled ink tail, glowing red eyes) facing LEFT, feet on the line y=240, body centered at x=128.
Roar: Frame 1: crouches low, head down. Frame 2: raises head, mouth opening, ink mane bristling. Frame 3: full roar, mouth wide open, head thrown forward, ink droplets and a few curved shock lines bursting from the mouth. Frame 4: same roar held, mane and tail whipping, more ink splatter.
```

### 3-2. 내려찍기 충격파 (바닥을 따라 퍼지는 먹물 물결)
- 파일 `ink_tiger_shockwave.png`, 1024×128 (256×128칸 × 4)
- 기준점: 칸 아래 y 120 = 바닥. 물결 하나가 왼쪽으로 달려 나가는 모양이다. 게임에서 옮기면서 그린다.

```
Pixel art sprite sheet, 4 frames in one horizontal row, each cell 256x128, total 1024x128.
A ground shockwave of ink: a crashing wave of black-purple ink running along the floor, moving to the LEFT. The floor line is at y=120 in every cell.
The wave is about 90px tall at its crest, with a curling front edge on the left, a trail of splashing droplets and lavender spray behind it on the right.
Frames: the wave churns and curls forward (animation loop while it travels). Frame 4 slightly lower and breaking apart, so it can also be used as the fade-out.
```

---

## 4. 먹 화공 (최종 보스)

모두 320칸, **왼쪽**을 보고, 발(옷자락 아래쪽 먹물 웅덩이) y 304.
이미 있는 `ink_painter_*` 시트와 같은 모습이다: 넓은 검은 갓, 빨간 눈, 기분 나쁘게 웃는 얼굴, 먹물 촉수처럼 흘러내리는 도포, 긴 붓.

```
(화공 공통 묘사 — 아래 프롬프트마다 붙인다)
The ink painter boss: a former human court painter turned ink yokai. Wide-brimmed black Korean gat hat with dangling beads, pale grinning face with glowing red eyes, a robe that dissolves into flowing purple-black ink tendrils and puddles at the bottom, holding a very long calligraphy brush dripping violet ink. Facing LEFT, bottom of the robe/ink puddle at y=304, body centered at x=160.
```

### 4-1. 그려서 불러내기
- 파일 `ink_painter_paint.png`, 1280×320 (320칸 × 4)

```
Pixel art sprite sheet, 4 frames in one horizontal row, each cell 320x320, total 1280x320.
[화공 공통 묘사]
Painting a creature into existence: Frame 1: raises the brush high, the brush tip glowing violet. Frame 2: sweeps the brush in a big circle in the air in front of him (to the left), leaving a glowing violet ink stroke. Frame 3: the stroke closes into a circle of glowing ink, the painter grinning. Frame 4: flicks the brush forward, the ink circle flashes bright (this is when the summoned enemy appears).
Keep the painted circle inside the cell, on the left side, around x=40..140, y=120..220.
```

### 4-2. 먹 붓질 탄 (날아가는 획)
- 파일 `ink_painter_stroke.png`, 512×64 (128×64칸 × 4)
- 기준점: 칸 가운데. 왼쪽으로 날아간다.

```
Pixel art sprite sheet, 4 frames in one horizontal row, each cell 128x64, total 512x64.
A flying calligraphy brush stroke of glowing violet-black ink, shaped like a thick crescent slash about 100px long, flying to the LEFT, thick and sharp at the front (left), thinning into dry-brush streaks and droplets at the back (right). Centered in the cell.
Frames: the stroke shimmers, the dry-brush tail flickers and sheds small droplets.
```

### 4-3. 사라지기 (먹물로 녹아 바닥에 스며듦)
- 파일 `ink_painter_vanish.png`, 1280×320 (320칸 × 4)

```
Pixel art sprite sheet, 4 frames in one horizontal row, each cell 320x320, total 1280x320.
[화공 공통 묘사]
Teleport out: Frame 1: hugs the brush, robe tendrils start to droop. Frame 2: the whole body melts downward like wet ink, hat sinking. Frame 3: only the hat and a tall splash of ink remain above a spreading puddle. Frame 4: just a flat glowing violet ink puddle on the ground with a few droplets falling into it.
```

### 4-4. 나타나기 (먹 획으로 다시 그려짐)
- 파일 `ink_painter_appear.png`, 1280×320 (320칸 × 4)

```
Pixel art sprite sheet, 4 frames in one horizontal row, each cell 320x320, total 1280x320.
[화공 공통 묘사]
Teleport in, as if painted back by invisible brush strokes: Frame 1: a glowing violet ink puddle with a few vertical brush strokes rising from it. Frame 2: rough calligraphy strokes outline the robe and hat silhouette. Frame 3: the body fills in with ink, strokes still glowing at the edges. Frame 4: fully formed in his normal pose, last ink drops falling.
Frame 4 must match the first frame of ink_painter_glide.
```

### 4-5. 2페이즈 전환 (가면이 깨지고 먹이 폭주)
- 파일 `ink_painter_phase.png`, 1280×320 (320칸 × 4)
- 체력 절반에서 한 번 나온다. 원래 사람이었다는 이야기를 보여 주는 장면이다.

```
Pixel art sprite sheet, 4 frames in one horizontal row, each cell 320x320, total 1280x320.
[화공 공통 묘사]
Phase change: Frame 1: staggers, clutching his face with one hand, the brush lowered. Frame 2: the pale grinning face cracks like porcelain, a glimpse of a tired, sad human painter's eye showing through the crack. Frame 3: black ink erupts from the cracks and from the robe, tendrils whipping wide, the hat tilting. Frame 4: stands taller and wilder, face half-covered in streaming ink with one huge red eye glowing, robe tendrils larger and more violent, brush raised.
```

---

## 만드는 순서 추천

1. 투척병 탄·튀김 (2장)
2. 졸개 솟아오르기 (1장)
3. 호랑이 포효·충격파 (2장)
4. 화공 (5장)

합쳐서 10장이다.
