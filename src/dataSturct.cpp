#pragma once
#include <vector>
#include <string>
#include <cmath>
#include <algorithm>

enum class CropType {
    WinterWheat,
    SpringBarley,
    Oats
};

struct CropParams {
    std::string name;
    float nominal_grain_mass;   // кг/м²
    float straw_to_grain_ratio; // коэффициент соломистости
    float nominal_height;       // м
    float min_grain_moisture;   // %
    float min_straw_moisture;   // %
    float diurnal_grain_amp;    // %
    float diurnal_straw_amp;    // %
};

struct CellStatic {
    float elevation = 0.0f;     // z (м)
    float slope_deg = 0.0f;     // угол уклона (град.)
    float smooth_factor = 1.0f; // K_плавн(i, j)
};

struct CellDynamic {
    float grain_mass = 0.0f;     // кг/м²
    float straw_mass = 0.0f;     // кг/м²
    float weed_mass = 0.0f;      // кг/м²
    float total_mass = 0.0f;     // суммарная биомасса (кг/м²)
    float stem_height = 0.0f;    // м
    float lodging = 0.0f;        // [0..1]
    float grain_moisture = 0.0f; // %
    float straw_moisture = 0.0f; // %
};

// Переключаемый и точечно редактируемый слой аномалии
struct AnomalyLayer {
    std::string name;
    bool enabled = true;            // глобальный вкл/выкл слоем
    std::vector<float> mask;        // размер width * height, значения [0.0f .. 1.0f]
};

class AgroField {
public:
    int width = 100;   // метров (ячеек по X)
    int height = 100;  // метров (ячеек по Y)
    float cell_size = 1.0f;
    float time_of_day = 8.0f; // часы [0.0 .. 24.0)

    CropParams current_crop;
    std::vector<CellStatic> grid;

    AnomalyLayer frost_strips;   // вымерзание полосами / точечно
    AnomalyLayer weed_patches;   // очаги сорняков
    AnomalyLayer lodging_zones;  // зоны полегания

    // Расчёт мгновенных параметров одной ячейки (i, j) в момент времени time_of_day
    CellDynamic evaluateCell(int i, int j) const;

    // Точечное переключение аномалии в ячейке (i, j) по клику мышью
    void toggleAnomalyAt(AnomalyLayer& layer, int i, int j) {
        int idx = j * width + i;
        layer.mask[idx] = (layer.mask[idx] > 0.5f) ? 0.0f : 1.0f;
    }
};