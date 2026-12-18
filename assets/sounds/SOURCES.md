# 효과음 출처

| 파일 | 출처 | 원본 이름 | 손본 것 |
| --- | --- | --- | --- |
| `slash_1.wav` | ElevenLabs Sound Effects (elevenlabs.io) | `Sword_Thrust_Whoosh.wav` | 0~0.17초만 남김 |
| `slash_2.wav` | ElevenLabs Sound Effects (elevenlabs.io) | `Quick_light_katana_s_#1` | 0.06초부터 0.55초 |
| `slash_3.wav` | ElevenLabs Sound Effects (elevenlabs.io) | `Quick_light_katana_s_#4` | 0.08초부터 0.58초 |
| `katana_b.wav` | ElevenLabs Sound Effects (elevenlabs.io) | `Quick_light_katana_s_#2` | 0.09초부터 0.75초 (예비) |
| `hit_heavy.wav` | ElevenLabs Sound Effects (elevenlabs.io) | `WEAPSwrd-Quick_sword_slash_so` | 0~0.66초 |
| `_synth/*.wav` | 직접 합성 (ffmpeg) | - | 처음 만든 임시 소리 |
| `footstep_1~3.wav` | **출처 확인 필요** (사용자가 넣음) | `footstep-reference-01~03.wav` | 원본이 너무 작아서 +11dB (최고 약 -18dB). 달리기 발 디딤 칸에서 돌아가며 튼다 |
| `enemy_hit_1~3.wav` | **출처 확인 필요** (사용자가 넣음) | `enemy-impact-reference-01~03.wav` | 최고 크기를 -8dB로 맞춤. 칼이 적에게 실제로 맞았을 때만 차례로 튼다 (`Enemy::TakeHit`) |
| `shield_block.wav` | 직접 합성 (ffmpeg aevalsrc) | - | 금속 "쨍" (1.9·2.7·4.2kHz 울림 + 낮은 둔탁음 + 짧은 잡음), 0.4초, 최고 -8dB. 방패에 막힐 때 |
| `hit_heavy.wav` (다시 씀) | 위 표 참고 | - | 방패 무사의 방패가 깨질 때 튼다 |

`slash_1~3.wav`는 2026-12-09 10:35에 사용자가 새 소리로 바꿨다 (각 약 0.16초). 위 표의 원본 이름은 처음 넣었던 것이다.

**"reference" 파일 주의:** 다른 게임 녹화에서 잘라 낸 소리라면 게임에 넣어 배포하면 안 된다. 그때는 느낌만 참고해서 새로 만든 소리로 바꾼다.

모두 모노 44.1kHz 16비트로 바꾸고, 끝 0.04초를 줄이며 크기를 비슷하게 맞췄다.

**라이선스 주의:** ElevenLabs 무료 요금제로 만든 소리는 출처 표시(elevenlabs.io)가 필요하거나 상업적 사용이 안 될 수 있다. 게임을 공개·판매하기 전에 https://elevenlabs.io/sound-effects-terms 를 다시 확인한다.

## 플레이어 피격과 사망

두 파일은 외부 샘플 없이 FFmpeg로 합성했다. 모노 44.1kHz 16비트 PCM이다.

- `player_hurt.wav` — 음높이가 빠르게 내려가는 저음과 필터링한 핑크 노이즈
- `player_fall.wav` — 매화가 흩어질 때 들리는 세 음의 잔향

## 여우불 사당

- `foxfire_bell.wav` — 외부 샘플 없이 FFmpeg로 합성한 두 음의 종소리


- nine_tails.wav — 구미호 각성용 8초 반복곡. 합성한 현악기와 북 소리로 제작.
- foxfire.wav — 각성 발동음. 상승하는 종소리와 바람을 합성해 제작.

## 원혼의 화공

- `painter_final.wav` — 외부 샘플 없이 합성한 48초 반복곡. 저음 북, 현을 뜯는 소리, 음이 흔들리는 선율을 120 BPM으로 겹쳤다.
