#pragma once

#include <cstdint>
#include <string>
#include <vector>

enum class CropType {
    WinterWheat,
    SpringBarley,
    Oats
};

struct CropParams {
    CropType type = CropType::WinterWheat;
    std::string name;
    float nominal_grain_mass = 0.45f;   // кг/м²
    float straw_to_grain_ratio = 1.25f; // коэффициент соломистости
    float nominal_height = 0.85f;       // м
    float min_grain_moisture = 13.5f;   // %
    float min_straw_moisture = 14.0f;   // %
    float diurnal_grain_amp = 3.0f;     // % (суточная амплитуда влажности зерна)
    float diurnal_straw_amp = 14.0f;    // % (суточная амплитуда влажности соломы)
};

CropParams getDefaultCropParams(CropType type);

struct CellStatic {
    float elevation = 0.0f;         // z (м)
    float slope_deg = 0.0f;         // уклон поверхности (град.)
    float smooth_factor = 1.0f;     // плавный коэффициент K_плавн(i, j)
    float diffuse_weed_base = 0.0f; // базовая масса перемешанных сорняков (кг/м²)
};

struct CellDynamic {
    float grain_mass = 0.0f;     // кг/м²
    float straw_mass = 0.0f;     // кг/м²
    float weed_mass = 0.0f;      // кг/м²
    float total_mass = 0.0f;     // суммарная биомасса (кг/м²)
    float stem_height = 0.0f;    // высота стеблестоя (м)
    float lodging = 0.0f;        // полегание [0..1]
    float grain_moisture = 0.0f; // %
    float straw_moisture = 0.0f; // %
};

// Переключаемый и точечно редактируемый слой аномалии
struct AnomalyLayer {
    std::string name;
    bool enabled = true;
    std::vector<float> mask; // размер width * height, значения [0.0f .. 1.0f]

    void resize(int width, int height, float init_val = 0.0f) {
        mask.assign(static_cast<size_t>(width * height), init_val);
    }

    float getAt(int i, int j, int width) const {
        if (!enabled || mask.empty()) return 0.0f;
        return mask[static_cast<size_t>(j * width + i)];
    }

    void setAt(int i, int j, int width, float value) {
        mask[static_cast<size_t>(j * width + i)] = value;
    }

    void toggleAt(int i, int j, int width) {
        size_t idx = static_cast<size_t>(j * width + i);
        mask[idx] = (mask[idx] > 0.5f) ? 0.0f : 1.0f;
    }
};

// Параметры генерации сценария поля
struct FieldConfig {
    uint32_t seed = 42;
    float relief_amplitude = 2.5f;   // амплитуда холмов (м)
    float hill_height = 3.0f;        // высота локального холма (м)
    float hill_sigma = 25.0f;        // радиус холма (м)
    float edge_decay_length = 20.0f; // длина затухания у края поля (м)
    float edge_drop = 0.25f;         // просадка урожайности у края [0..1]

    // Перемешанные по полю сорняки (диффузный фон)
    float diffuse_weed_mass = 0.07f; // средняя масса перемешанных сорняков (кг/м²)
    float edge_weed_boost = 0.14f;   // усиление засорённости у краёв поля (кг/м²)

    // Параметры полос вымерзания
    float normal_strip_m = 50.0f;    // ширина нормальной полосы (м)
    float frost_strip_m = 30.0f;     // ширина перемёрзшей полосы (м)
    float strip_angle_deg = 0.0f;    // угол поворота полос (град.)
    float strip_transition_m = 1.5f; // ширина переходной кромки (м)
};