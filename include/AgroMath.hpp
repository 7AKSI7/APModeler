#pragma once

#include <cstdint>

namespace AgroMath {

float clampf(float val, float min_val, float max_val);
float lerpf(float a, float b, float t);
float smoothstep(float edge0, float edge1, float x);

// Детерминированный 2D-шум без внешних зависимостей
float valueNoise2D(float x, float y, uint32_t seed);
float fbm2D(float x, float y, uint32_t seed, int octaves = 3);

// Суточный коэффициент росы и прогрева F_сут(t) в [0..1], t в часах [0..24)
float diurnalMoistureFactor(float time_of_day);

} // namespace AgroMath